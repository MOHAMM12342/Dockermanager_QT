#ifndef PROJECTFACADE_H
#define PROJECTFACADE_H

#include "ComposeExporter.h"
#include "DockerfileIO.h"
#include "JsonIO.h"

#include <QObject>
#include <QString>

class Container;
class IContainerRuntime;
class Image;
class Network;
class ProjectModel;
class Resource;
class Stack;
class Volume;

/**
 * @brief Point d'entrée unique de l'interface vers le modèle (contrôleur).
 *
 * Crée et supprime les ressources en appliquant les règles de cohérence,
 * pilote le cycle de vie des conteneurs via un IContainerRuntime et délègue
 * la persistance à JsonIO, DockerfileIO et ComposeExporter. En cas d'échec,
 * le message est disponible avec lastError() et émis par errorOccurred().
 *
 * @author NOM Prénom (à compléter)
 */
class ProjectFacade : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief Crée le modèle et choisit le moteur : Docker réel si l'application
     *        est lancée avec --docker et que Docker est disponible, sinon simulation.
     */
    explicit ProjectFacade(QObject *parent = nullptr);

    /** @brief Modèle du projet (à donner aux vues). */
    ProjectModel *getModel() const;
    /** @brief Nom du moteur utilisé (« simulation » ou « Docker »). */
    QString runtimeName() const;

    Stack *createStack(const QString &name);
    Container *createContainer(Stack *s, const QString &name, Image *img);
    Image *createImage(const QString &repo, const QString &tag, Image *parent);
    Volume *createVolume(const QString &name, const QString &driver);
    Network *createNetwork(const QString &name, const QString &subnet);
    /** @brief Change le parent (FROM) d'une image ; refuse les cycles. */
    bool setImageParent(Image *img, Image *parent);
    /** @brief Supprime une ressource si les règles de cohérence le permettent. */
    bool remove(Resource *r);

    void start(Container *c);
    void stop(Container *c);
    void pause(Container *c);
    void unpause(Container *c);

    /** @brief Enregistre le projet au format JSON. */
    bool save(const QString &path);
    /** @brief Charge un projet JSON (remplace le projet courant). */
    bool load(const QString &path);
    bool exportDockerfile(Image *img, const QString &path);
    /** @brief Importe un Dockerfile comme nouvelle image (FROM résolu parmi les images du projet). */
    Image *importDockerfile(const QString &path);
    bool exportCompose(Stack *s, const QString &path);

    /** @brief Message de la dernière erreur. */
    QString lastError() const;

signals:
    /** @brief Une opération a échoué. */
    void errorOccurred(const QString &msg);

private:
    bool fail(const QString &msg);
    Container *containerNamed(const QString &name) const;

    ProjectModel *model = nullptr;
    IContainerRuntime *runtime = nullptr;
    QString m_lastError;
    JsonIO jsonIO;
    DockerfileIO dockerfileIO;
    ComposeExporter composeExporter;
};

#endif // PROJECTFACADE_H
