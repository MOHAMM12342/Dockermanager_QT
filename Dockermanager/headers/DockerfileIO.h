#ifndef DOCKERFILEIO_H
#define DOCKERFILEIO_H

#include <QString>

class Image;

/**
 * @brief Export / import d'une image au format Dockerfile (FROM, LABEL, ENV, EXPOSE).
 * @author NOM Prénom (à compléter)
 */
class DockerfileIO
{
public:
    /** @brief Label où importImage() mémorise la ligne FROM (résolue ensuite par ProjectFacade). */
    static constexpr const char *FromLabel = "dockermanager.from";

    /** @brief Écrit le Dockerfile de @p img (variables et ports locaux, FROM = parent). */
    bool exportImage(Image *img, const QString &path) const;
    /**
     * @brief Lit un Dockerfile et crée une nouvelle image (non rattachée au projet).
     * @return nullptr si le fichier est illisible ou sans instruction FROM.
     */
    Image *importImage(const QString &path) const;
};

#endif // DOCKERFILEIO_H
