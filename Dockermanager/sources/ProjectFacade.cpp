#include "ProjectFacade.h"

#include "Container.h"
#include "DockerCliRuntime.h"
#include "Image.h"
#include "Network.h"
#include "ProjectModel.h"
#include "SimulatedRuntime.h"
#include "Stack.h"
#include "Volume.h"

#include <QCoreApplication>

ProjectFacade::ProjectFacade(QObject *parent)
    : QObject(parent)
    , model(new ProjectModel(this))
{
    const bool forceSimulation = QCoreApplication::arguments().contains(QStringLiteral("--simulation"));
    if (!forceSimulation) {
        auto *docker = new DockerCliRuntime(this);
        if (docker->isAvailable()) {
            runtime = docker;
        } else {
            delete docker;
        }
    }
    if (runtime == nullptr) {
        runtime = new SimulatedRuntime(this);
    }

    // Le runtime identifie les conteneurs par leur nom ; le modèle, par leur identifiant.
    connect(runtime, &IContainerRuntime::stateChanged, this, [this](const QString &name, State state) {
        if (Container *c = containerNamed(name)) {
            model->updateState(c->getId(), state);
        }
    });
    connect(runtime, &IContainerRuntime::statsChanged, this,
            [this](const QString &name, double cpu, double memory) {
                Container *c = containerNamed(name);
                if (c != nullptr && c->state() == State::Running) {
                    model->updateStats(c->getId(), cpu, memory);
                }
            });
    connect(runtime, &IContainerRuntime::errorOccurred, this, &ProjectFacade::fail);
}

ProjectModel *ProjectFacade::getModel() const
{
    return model;
}

QString ProjectFacade::runtimeName() const
{
    return runtime->name();
}

// ============================================================ Création

Stack *ProjectFacade::createStack(const QString &name)
{
    if (!ProjectModel::isValidName(name)) {
        fail(tr("Nom de stack invalide : « %1 ».").arg(name));
        return nullptr;
    }
    auto *stack = new Stack(name);
    model->add(stack);
    return stack;
}

Container *ProjectFacade::createContainer(Stack *s, const QString &name, Image *img)
{
    if (s == nullptr) {
        fail(tr("Créez d'abord une stack (Ajouter → Stack)."));
        return nullptr;
    }
    if (img == nullptr) {
        fail(tr("Un conteneur utilise exactement une image : créez d'abord une image."));
        return nullptr;
    }
    if (!ProjectModel::isValidName(name) || model->isContainerNameUsed(name)) {
        fail(tr("Nom de conteneur invalide ou déjà utilisé : « %1 ».").arg(name));
        return nullptr;
    }
    auto *container = new Container(name, img);
    model->addContainer(s, container);
    return container;
}

Image *ProjectFacade::createImage(const QString &repo, const QString &tag, Image *parent)
{
    if (!ProjectModel::isValidName(repo) || tag.trimmed().isEmpty()) {
        fail(tr("Dépôt ou tag d'image invalide."));
        return nullptr;
    }
    auto *image = new Image(repo, tag, parent);
    model->add(image);
    return image;
}

Volume *ProjectFacade::createVolume(const QString &name, const QString &driver)
{
    if (!ProjectModel::isValidName(name)) {
        fail(tr("Nom de volume invalide : « %1 ».").arg(name));
        return nullptr;
    }
    auto *volume = new Volume(name, driver);
    model->add(volume);
    return volume;
}

Network *ProjectFacade::createNetwork(const QString &name, const QString &subnet)
{
    if (!ProjectModel::isValidName(name)) {
        fail(tr("Nom de réseau invalide : « %1 ».").arg(name));
        return nullptr;
    }
    if (!subnet.isEmpty() && !Network::isValidCidr(subnet)) {
        fail(tr("Sous-réseau invalide : « %1 » (format attendu : 172.20.0.0/16).").arg(subnet));
        return nullptr;
    }
    auto *network = new Network(name, subnet);
    model->add(network);
    return network;
}

bool ProjectFacade::setImageParent(Image *img, Image *parent)
{
    if (img == nullptr) {
        return false;
    }
    if (!img->setParent(parent)) {
        return fail(tr("« %1 » dérive déjà de « %2 » : ce choix créerait un cycle de parenté.")
                        .arg(parent->displayName(), img->displayName()));
    }
    model->notifyChanged(img);
    return true;
}

bool ProjectFacade::remove(Resource *r)
{
    QString error;
    if (!model->remove(r, &error)) {
        return fail(error);
    }
    return true;
}

// ================================================== Cycle de vie

void ProjectFacade::start(Container *c)
{
    if (c == nullptr) {
        return;
    }
    if (c->state() == State::Running || c->state() == State::Paused) {
        fail(tr("Le conteneur « %1 » est déjà démarré.").arg(c->getName()));
        return;
    }
    runtime->start(c->getName());
}

void ProjectFacade::stop(Container *c)
{
    if (c == nullptr) {
        return;
    }
    if (c->state() != State::Running && c->state() != State::Paused) {
        fail(tr("Le conteneur « %1 » n'est pas démarré.").arg(c->getName()));
        return;
    }
    runtime->stop(c->getName());
}

void ProjectFacade::pause(Container *c)
{
    if (c == nullptr) {
        return;
    }
    if (c->state() != State::Running) {
        fail(tr("Seul un conteneur en cours d'exécution peut être mis en pause."));
        return;
    }
    runtime->pause(c->getName());
}

void ProjectFacade::unpause(Container *c)
{
    if (c == nullptr) {
        return;
    }
    if (c->state() != State::Paused) {
        fail(tr("Le conteneur « %1 » n'est pas en pause.").arg(c->getName()));
        return;
    }
    runtime->unpause(c->getName());
}

// ================================================ Fichiers

bool ProjectFacade::save(const QString &path)
{
    return jsonIO.save(model, path) || fail(tr("Impossible d'écrire « %1 ».").arg(path));
}

bool ProjectFacade::load(const QString &path)
{
    return jsonIO.load(model, path)
           || fail(tr("Impossible de lire « %1 » (fichier absent ou JSON invalide).").arg(path));
}

bool ProjectFacade::exportDockerfile(Image *img, const QString &path)
{
    if (img == nullptr) {
        return fail(tr("Sélectionnez une image à exporter."));
    }
    return dockerfileIO.exportImage(img, path) || fail(tr("Impossible d'écrire « %1 ».").arg(path));
}

Image *ProjectFacade::importDockerfile(const QString &path)
{
    Image *image = dockerfileIO.importImage(path);
    if (image == nullptr) {
        fail(tr("Dockerfile illisible ou sans instruction FROM : « %1 ».").arg(path));
        return nullptr;
    }
    // Résolution du FROM parmi les images du projet (« nginx » = « nginx:latest »)
    QString from = image->labels().value(QLatin1String(DockerfileIO::FromLabel));
    if (!from.isEmpty() && !from.contains(QLatin1Char(':'))) {
        from += QStringLiteral(":latest");
    }
    for (Image *candidate : model->images()) {
        if (candidate->displayName() == from) {
            image->setParent(candidate);
        }
    }
    model->add(image);
    if (!from.isEmpty() && image->parent() == nullptr) {
        fail(tr("Image importée, mais l'image parente « %1 » n'existe pas dans le projet.").arg(from));
    }
    return image;
}

bool ProjectFacade::exportCompose(Stack *s, const QString &path)
{
    if (s == nullptr) {
        return fail(tr("Sélectionnez une stack (ou un de ses conteneurs) à exporter."));
    }
    return composeExporter.exportStack(s, path) || fail(tr("Impossible d'écrire « %1 ».").arg(path));
}

QString ProjectFacade::lastError() const
{
    return m_lastError;
}

bool ProjectFacade::fail(const QString &msg)
{
    m_lastError = msg;
    emit errorOccurred(msg);
    return false;
}

Container *ProjectFacade::containerNamed(const QString &name) const
{
    for (Container *c : model->allContainers()) {
        if (c->getName() == name) {
            return c;
        }
    }
    return nullptr;
}
