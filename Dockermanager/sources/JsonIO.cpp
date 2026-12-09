#include "JsonIO.h"

#include "Container.h"
#include "Image.h"
#include "Mount.h"
#include "Network.h"
#include "ProjectModel.h"
#include "Stack.h"
#include "SubElements.h"
#include "Volume.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {

QJsonObject labelsToJson(const Resource *r)
{
    QJsonObject labels;
    const QMap<QString, QString> map = r->labels();
    for (auto it = map.cbegin(); it != map.cend(); ++it) {
        labels.insert(it.key(), it.value());
    }
    return labels;
}

void labelsFromJson(Resource *r, const QJsonObject &o)
{
    const QJsonObject labels = o.value(QStringLiteral("labels")).toObject();
    for (auto it = labels.constBegin(); it != labels.constEnd(); ++it) {
        r->setLabel(it.key(), it.value().toString());
    }
}

QJsonArray envToJson(const QList<EnvVar *> &env)
{
    QJsonArray array;
    for (const EnvVar *var : env) {
        array.append(QJsonObject{{QStringLiteral("key"), var->key()}, {QStringLiteral("value"), var->value()}});
    }
    return array;
}

QString stateKey(State s)
{
    switch (s) {
    case State::Created:
        return QStringLiteral("created");
    case State::Running:
        return QStringLiteral("running");
    case State::Paused:
        return QStringLiteral("paused");
    case State::Stopped:
        return QStringLiteral("stopped");
    }
    return QStringLiteral("created");
}

RestartPolicy restartFromKey(const QString &key)
{
    if (key == QLatin1String("always")) {
        return RestartPolicy::Always;
    }
    if (key == QLatin1String("on-failure")) {
        return RestartPolicy::OnFailure;
    }
    return RestartPolicy::No;
}

} // namespace

bool JsonIO::save(ProjectModel *m, const QString &path) const
{
    if (m == nullptr) {
        return false;
    }
    QJsonArray images;
    for (const Image *img : m->images()) {
        QJsonArray exposed;
        for (int port : img->exposedPorts()) {
            exposed.append(port);
        }
        images.append(QJsonObject{
            {QStringLiteral("id"), img->getId()},
            {QStringLiteral("repository"), img->repository()},
            {QStringLiteral("tag"), img->tag()},
            {QStringLiteral("parent"), img->parent() != nullptr ? QJsonValue(img->parent()->getId()) : QJsonValue()},
            {QStringLiteral("env"), envToJson(img->env())},
            {QStringLiteral("exposedPorts"), exposed},
            {QStringLiteral("labels"), labelsToJson(img)},
        });
    }

    QJsonArray volumes;
    for (const Volume *v : m->volumes()) {
        volumes.append(QJsonObject{{QStringLiteral("id"), v->getId()},
                                   {QStringLiteral("name"), v->getName()},
                                   {QStringLiteral("driver"), v->driver()},
                                   {QStringLiteral("labels"), labelsToJson(v)}});
    }

    QJsonArray networks;
    for (const Network *n : m->networks()) {
        networks.append(QJsonObject{{QStringLiteral("id"), n->getId()},
                                    {QStringLiteral("name"), n->getName()},
                                    {QStringLiteral("driver"), n->driver()},
                                    {QStringLiteral("subnet"), n->subnet()},
                                    {QStringLiteral("labels"), labelsToJson(n)}});
    }

    QJsonArray stacks;
    for (const Stack *s : m->stacks()) {
        QJsonArray containers;
        for (const Container *c : s->containers()) {
            QJsonArray ports;
            for (const PortMapping *p : c->ports()) {
                ports.append(QJsonObject{{QStringLiteral("hostPort"), p->hostPort()},
                                         {QStringLiteral("containerPort"), p->containerPort()},
                                         {QStringLiteral("protocol"), toString(p->protocol())}});
            }
            QJsonArray mounts;
            for (const Mount *mount : c->mounts()) {
                QJsonObject o{{QStringLiteral("kind"), mount->kind()},
                              {QStringLiteral("target"), mount->target()},
                              {QStringLiteral("readOnly"), mount->isReadOnly()}};
                if (const auto *bind = dynamic_cast<const BindMount *>(mount)) {
                    o.insert(QStringLiteral("hostPath"), bind->hostPath());
                } else if (const auto *vm = dynamic_cast<const VolumeMount *>(mount)) {
                    o.insert(QStringLiteral("volume"), vm->volume() != nullptr ? vm->volume()->getId() : QString());
                } else if (const auto *tmpfs = dynamic_cast<const TmpfsMount *>(mount)) {
                    o.insert(QStringLiteral("sizeMb"), tmpfs->sizeMb());
                }
                mounts.append(o);
            }
            QJsonArray attached;
            for (const Network *n : c->networks()) {
                attached.append(n->getId());
            }
            QJsonValue health;
            if (const Healthcheck *h = c->healthcheck()) {
                health = QJsonObject{{QStringLiteral("command"), h->command()},
                                     {QStringLiteral("intervalSec"), h->intervalSec()}};
            }
            containers.append(QJsonObject{
                {QStringLiteral("id"), c->getId()},
                {QStringLiteral("name"), c->getName()},
                {QStringLiteral("image"), c->image() != nullptr ? c->image()->getId() : QString()},
                {QStringLiteral("state"), stateKey(c->state())},
                {QStringLiteral("restartPolicy"), toString(c->restartPolicy())},
                {QStringLiteral("ports"), ports},
                {QStringLiteral("env"), envToJson(c->env())},
                {QStringLiteral("mounts"), mounts},
                {QStringLiteral("networks"), attached},
                {QStringLiteral("healthcheck"), health},
                {QStringLiteral("labels"), labelsToJson(c)},
            });
        }
        stacks.append(QJsonObject{{QStringLiteral("id"), s->getId()},
                                  {QStringLiteral("name"), s->getName()},
                                  {QStringLiteral("containers"), containers},
                                  {QStringLiteral("labels"), labelsToJson(s)}});
    }

    const QJsonObject root{{QStringLiteral("format"), QStringLiteral("dockermanager")},
                           {QStringLiteral("version"), 1},
                           {QStringLiteral("images"), images},
                           {QStringLiteral("volumes"), volumes},
                           {QStringLiteral("networks"), networks},
                           {QStringLiteral("stacks"), stacks}};

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}

bool JsonIO::load(ProjectModel *m, const QString &path) const
{
    if (m == nullptr) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()
        || doc.object().value(QStringLiteral("format")).toString() != QLatin1String("dockermanager")) {
        return false;
    }
    const QJsonObject root = doc.object();

    // 1) Images (parents résolus dans un second temps : l'ordre du fichier est libre)
    QHash<QString, Image *> images;
    QList<Image *> imageList;
    for (const QJsonValue &value : root.value(QStringLiteral("images")).toArray()) {
        const QJsonObject o = value.toObject();
        auto *img = new Image(o.value(QStringLiteral("repository")).toString(),
                              o.value(QStringLiteral("tag")).toString(QStringLiteral("latest")));
        for (const QJsonValue &e : o.value(QStringLiteral("env")).toArray()) {
            img->addEnvVar(new EnvVar(e.toObject().value(QStringLiteral("key")).toString(),
                                      e.toObject().value(QStringLiteral("value")).toString()));
        }
        QList<int> exposed;
        for (const QJsonValue &p : o.value(QStringLiteral("exposedPorts")).toArray()) {
            exposed.append(p.toInt());
        }
        img->setExposedPorts(exposed);
        labelsFromJson(img, o);
        images.insert(o.value(QStringLiteral("id")).toString(), img);
        imageList.append(img);
    }
    for (const QJsonValue &value : root.value(QStringLiteral("images")).toArray()) {
        const QJsonObject o = value.toObject();
        Image *img = images.value(o.value(QStringLiteral("id")).toString());
        Image *parent = images.value(o.value(QStringLiteral("parent")).toString());
        if (img != nullptr && parent != nullptr) {
            img->setParent(parent); // refuse les cycles éventuels d'un fichier corrompu
        }
    }

    // 2) Volumes et réseaux
    QHash<QString, Volume *> volumes;
    QList<Volume *> volumeList;
    for (const QJsonValue &value : root.value(QStringLiteral("volumes")).toArray()) {
        const QJsonObject o = value.toObject();
        auto *v = new Volume(o.value(QStringLiteral("name")).toString(),
                             o.value(QStringLiteral("driver")).toString(QStringLiteral("local")));
        labelsFromJson(v, o);
        volumes.insert(o.value(QStringLiteral("id")).toString(), v);
        volumeList.append(v);
    }
    QHash<QString, Network *> networks;
    QList<Network *> networkList;
    for (const QJsonValue &value : root.value(QStringLiteral("networks")).toArray()) {
        const QJsonObject o = value.toObject();
        auto *n = new Network(o.value(QStringLiteral("name")).toString(), o.value(QStringLiteral("subnet")).toString(),
                              o.value(QStringLiteral("driver")).toString(QStringLiteral("bridge")));
        labelsFromJson(n, o);
        networks.insert(o.value(QStringLiteral("id")).toString(), n);
        networkList.append(n);
    }

    // 3) Stacks et conteneurs
    QList<Stack *> stackList;
    for (const QJsonValue &value : root.value(QStringLiteral("stacks")).toArray()) {
        const QJsonObject so = value.toObject();
        auto *stack = new Stack(so.value(QStringLiteral("name")).toString());
        labelsFromJson(stack, so);
        for (const QJsonValue &cv : so.value(QStringLiteral("containers")).toArray()) {
            const QJsonObject o = cv.toObject();
            auto *c = new Container(o.value(QStringLiteral("name")).toString(),
                                    images.value(o.value(QStringLiteral("image")).toString()));
            // Rien ne tourne à l'ouverture d'un projet : un conteneur actif est noté « arrêté ».
            const QString state = o.value(QStringLiteral("state")).toString();
            c->setState(state == QLatin1String("created") ? State::Created : State::Stopped);
            c->setRestartPolicy(restartFromKey(o.value(QStringLiteral("restartPolicy")).toString()));
            for (const QJsonValue &p : o.value(QStringLiteral("ports")).toArray()) {
                const QJsonObject po = p.toObject();
                c->addPort(new PortMapping(po.value(QStringLiteral("hostPort")).toInt(),
                                           po.value(QStringLiteral("containerPort")).toInt(),
                                           protocolFromString(po.value(QStringLiteral("protocol")).toString())));
            }
            for (const QJsonValue &e : o.value(QStringLiteral("env")).toArray()) {
                c->addEnvVar(new EnvVar(e.toObject().value(QStringLiteral("key")).toString(),
                                        e.toObject().value(QStringLiteral("value")).toString()));
            }
            for (const QJsonValue &mv : o.value(QStringLiteral("mounts")).toArray()) {
                const QJsonObject mo = mv.toObject();
                const QString kind = mo.value(QStringLiteral("kind")).toString();
                const QString target = mo.value(QStringLiteral("target")).toString();
                const bool readOnly = mo.value(QStringLiteral("readOnly")).toBool();
                if (kind == QLatin1String("bind")) {
                    c->addMount(new BindMount(mo.value(QStringLiteral("hostPath")).toString(), target, readOnly));
                } else if (kind == QLatin1String("volume")) {
                    c->addMount(new VolumeMount(volumes.value(mo.value(QStringLiteral("volume")).toString()), target,
                                                readOnly));
                } else if (kind == QLatin1String("tmpfs")) {
                    c->addMount(new TmpfsMount(mo.value(QStringLiteral("sizeMb")).toInt(64), target));
                }
            }
            for (const QJsonValue &n : o.value(QStringLiteral("networks")).toArray()) {
                c->attachNetwork(networks.value(n.toString()));
            }
            const QJsonObject ho = o.value(QStringLiteral("healthcheck")).toObject();
            if (!ho.isEmpty()) {
                c->setHealthcheck(new Healthcheck(ho.value(QStringLiteral("command")).toString(),
                                                  ho.value(QStringLiteral("intervalSec")).toInt(30)));
            }
            labelsFromJson(c, o);
            stack->addContainer(c);
        }
        stackList.append(stack);
    }

    // 4) Le fichier est valide : on remplace le projet courant
    m->clear();
    for (Image *img : std::as_const(imageList)) {
        m->add(img);
    }
    for (Volume *v : std::as_const(volumeList)) {
        m->add(v);
    }
    for (Network *n : std::as_const(networkList)) {
        m->add(n);
    }
    for (Stack *s : std::as_const(stackList)) {
        m->add(s);
    }
    return true;
}
