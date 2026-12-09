#ifndef JSONIO_H
#define JSONIO_H

#include <QString>

class ProjectModel;

/**
 * @brief Sauvegarde et chargement du projet complet au format JSON.
 *
 * Les références entre ressources (image d'un conteneur, parent FROM, volume
 * d'un montage, réseaux) sont enregistrées par identifiant.
 *
 * @author NOM Prénom (à compléter)
 */
class JsonIO
{
public:
    /** @brief Écrit tout le projet dans @p path. */
    bool save(ProjectModel *m, const QString &path) const;
    /**
     * @brief Remplace le contenu du modèle par le projet lu dans @p path.
     * @return false (modèle inchangé) si le fichier est illisible ou invalide.
     */
    bool load(ProjectModel *m, const QString &path) const;
};

#endif // JSONIO_H
