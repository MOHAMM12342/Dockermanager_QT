#ifndef RESOURCE_H
#define RESOURCE_H

#include <QMap>
#include <QString>

/**
 * @brief Classe de base abstraite de tous les éléments du projet
 *        (Stack, Container, Image, Volume, Network).
 *
 * Une ressource possède un identifiant unique généré automatiquement,
 * un nom et des labels clé/valeur.
 *
 * @author NOM Prénom (à compléter)
 */
class Resource
{
public:
    /** @brief Type concret de la ressource (évite les dynamic_cast dans le modèle). */
    enum class Kind { Stack, Container, Image, Volume, Network };

    /**
     * @brief Construit une ressource avec un nouvel identifiant unique.
     * @param name Nom initial.
     */
    explicit Resource(const QString &name);
    virtual ~Resource() = default;

    Resource(const Resource &) = delete;
    Resource &operator=(const Resource &) = delete;

    /** @brief Identifiant unique (12 caractères hexadécimaux). */
    QString getId() const;
    /** @brief Nom de la ressource. */
    QString getName() const;
    /** @brief Modifie le nom de la ressource. */
    virtual void setName(const QString &name);
    /** @brief Texte affiché dans l'arborescence (le nom par défaut). */
    virtual QString displayName() const;

    /** @brief Ajoute ou remplace un label. */
    void setLabel(const QString &key, const QString &value);
    /** @brief Tous les labels de la ressource. */
    QMap<QString, QString> labels() const;

    /** @brief Type concret de la ressource. */
    virtual Kind kind() const = 0;

protected:
    QString m_id;                    ///< Identifiant unique
    QString m_name;                  ///< Nom
    QMap<QString, QString> m_labels; ///< Labels clé/valeur
};

#endif // RESOURCE_H
