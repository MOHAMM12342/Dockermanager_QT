#ifndef MOUNT_H
#define MOUNT_H

#include <QString>

class Volume;

/**
 * @brief Montage abstrait d'un conteneur (bind, volume ou tmpfs).
 * @author NOM Prénom (à compléter)
 */
class Mount
{
public:
    /**
     * @param target   Chemin de montage dans le conteneur.
     * @param readOnly Montage en lecture seule.
     */
    explicit Mount(const QString &target, bool readOnly = false);
    virtual ~Mount() = default;

    Mount(const Mount &) = delete;
    Mount &operator=(const Mount &) = delete;

    QString target() const;
    void setTarget(const QString &target);
    bool isReadOnly() const;
    void setReadOnly(bool readOnly);

    /** @brief Type du montage : « bind », « volume » ou « tmpfs ». */
    virtual QString kind() const = 0;
    /** @brief Source affichable (chemin hôte, nom du volume ou taille). */
    virtual QString source() const = 0;

protected:
    QString m_target;
    bool m_readOnly = false;
};

/**
 * @brief Montage d'un dossier de l'hôte dans le conteneur.
 * @author NOM Prénom (à compléter)
 */
class BindMount : public Mount
{
public:
    BindMount(const QString &hostPath, const QString &target, bool readOnly = false);

    QString hostPath() const;
    void setHostPath(const QString &path);

    QString kind() const override;
    QString source() const override;

private:
    QString m_hostPath;
};

/**
 * @brief Montage d'un Volume du projet dans le conteneur.
 * @author NOM Prénom (à compléter)
 */
class VolumeMount : public Mount
{
public:
    VolumeMount(Volume *volume, const QString &target, bool readOnly = false);

    Volume *volume() const;
    void setVolume(Volume *volume);

    QString kind() const override;
    QString source() const override;

private:
    Volume *m_volume = nullptr; ///< Volume référencé (non possédé)
};

/**
 * @brief Système de fichiers temporaire en mémoire.
 * @author NOM Prénom (à compléter)
 */
class TmpfsMount : public Mount
{
public:
    TmpfsMount(int sizeMb, const QString &target);

    int sizeMb() const;
    void setSizeMb(int sizeMb);

    QString kind() const override;
    QString source() const override;

private:
    int m_sizeMb = 64;
};

#endif // MOUNT_H
