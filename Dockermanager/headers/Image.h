#ifndef IMAGE_H
#define IMAGE_H

#include "Resource.h"

#include <QList>

class EnvVar;

/**
 * @brief Image Docker (repository:tag) pouvant dériver d'une image parente (FROM).
 *
 * Les variables ENV et les ports EXPOSE sont hérités du parent et peuvent être
 * surchargés localement. Le nom de la ressource est le repository.
 *
 * @author NOM Prénom (à compléter)
 */
class Image : public Resource
{
public:
    Image(const QString &repository, const QString &tag = QStringLiteral("latest"),
          Image *parent = nullptr);
    /** @brief Détruit les variables possédées et se détache du parent et des enfants. */
    ~Image() override;

    Kind kind() const override { return Kind::Image; }
    /** @brief « repository:tag ». */
    QString displayName() const override;
    /** @brief Renommer une image change son repository. */
    void setName(const QString &name) override;

    QString repository() const;
    void setRepository(const QString &repository);
    QString tag() const;
    void setTag(const QString &tag);

    /** @brief Image parente (FROM) ou nullptr. */
    Image *parent() const;
    /**
     * @brief Change l'image parente.
     * @return false (et ne change rien) si cela créerait un cycle de parenté.
     */
    bool setParent(Image *p);
    /** @brief Images dérivant directement de celle-ci (autre extrémité de l'association FROM). */
    QList<Image *> getChildren() const;
    /** @brief Vrai si prendre @p p comme parent créerait un cycle. */
    bool wouldCreateCycle(const Image *p) const;

    /** @brief Variables définies localement (possédées). */
    const QList<EnvVar *> &env() const;
    /** @brief Ajoute une variable ; l'image en devient propriétaire. */
    void addEnvVar(EnvVar *e);
    /** @brief Supprime et détruit la variable d'indice @p index. */
    void removeEnvVar(int index);
    /** @brief Variables effectives : héritées du parent puis surchargées localement. */
    QList<EnvVar *> effectiveEnv() const;
    /** @brief Vrai si la clé vient uniquement d'un ancêtre (non surchargée localement). */
    bool isInherited(const QString &key) const;
    /** @brief Image (elle-même ou un ancêtre) qui possède la variable @p var, sinon nullptr. */
    const Image *ownerOf(const EnvVar *var) const;

    /** @brief Ports EXPOSE déclarés localement. */
    QList<int> exposedPorts() const;
    void setExposedPorts(const QList<int> &ports);
    /** @brief Ports exposés effectifs (hérités + locaux), triés sans doublons. */
    QList<int> effectiveExposedPorts() const;

private:
    QString m_repository;
    QString m_tag;
    Image *m_parent = nullptr;     ///< Association FROM 0..1 (non possédée)
    QList<EnvVar *> m_env;         ///< Composition 0..*
    QList<int> m_exposedPorts;
    QList<Image *> m_children;     ///< Extrémité inverse de l'association FROM
};

#endif // IMAGE_H
