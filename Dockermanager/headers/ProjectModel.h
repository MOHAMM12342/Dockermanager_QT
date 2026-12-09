#ifndef PROJECTMODEL_H
#define PROJECTMODEL_H

#include "Enums.h"

#include <QAbstractItemModel>
#include <QList>

class Container;
class Image;
class Network;
class Resource;
class Stack;
class Volume;

/**
 * @brief Modèle Qt (arborescence) du projet : racine de toutes les ressources.
 *
 * Structure de l'arbre :
 * @code
 * Stacks   ─ Stack ─ Container
 * Images   ─ Image
 * Volumes  ─ Volume
 * Réseaux  ─ Network
 * @endcode
 * Le modèle possède les Stack, Image, Volume et Network (et, via les stacks,
 * les conteneurs). Il applique les règles de cohérence lors des suppressions.
 *
 * @author NOM Prénom (à compléter)
 */
class ProjectModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    /** @brief Les quatre nœuds catégories sous la racine. */
    enum Category { Stacks = 0, Images, Volumes, Networks, CategoryCount };

    /** @brief Rôle utilisé par la recherche (vide pour les catégories). */
    static constexpr int SearchRole = Qt::UserRole + 1;

    explicit ProjectModel(QObject *parent = nullptr);
    ~ProjectModel() override;

    // --- Interface QAbstractItemModel ---
    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    // --- Navigation ---
    /** @brief Ressource associée à un index (nullptr pour une catégorie). */
    Resource *resourceFromIndex(const QModelIndex &index) const;
    /** @brief Index d'une ressource dans l'arbre. */
    QModelIndex indexOf(Resource *resource) const;
    /** @brief Index d'un nœud catégorie. */
    QModelIndex categoryIndex(Category category) const;

    // --- Gestion des ressources ---
    /** @brief Ajoute une Stack, Image, Volume ou Network (le modèle en devient propriétaire). */
    bool add(Resource *resource);
    /** @brief Ajoute un conteneur dans une stack (la stack en devient propriétaire). */
    bool addContainer(Stack *stack, Container *container);
    /**
     * @brief Supprime une ressource si les règles de cohérence le permettent.
     * @param error Reçoit la raison du refus éventuel.
     */
    bool remove(Resource *resource, QString *error = nullptr);
    /** @brief Recherche une ressource (conteneurs compris) par identifiant. */
    Resource *findById(const QString &id) const;
    /** @brief Vide le projet. */
    void clear();
    /** @brief Remplace le projet par un exemple (pour tester l'interface). */
    void loadDemo();
    /**
     * @brief Signale qu'une ressource a été modifiée directement
     *        (met à jour la vue et émet resourceChanged()).
     */
    void notifyChanged(Resource *resource);

    QList<Stack *> stacks() const;
    QList<Image *> images() const;
    QList<Volume *> volumes() const;
    QList<Network *> networks() const;
    QList<Container *> allContainers() const;
    /** @brief Stack qui contient @p container (nullptr si aucune). */
    Stack *stackOf(const Container *container) const;
    /** @brief Nombre total de ressources (conteneurs compris). */
    int resourceCount() const;

    // --- Règles de cohérence ---
    bool isImageInUse(const Image *image) const;
    bool isVolumeInUse(const Volume *volume) const;
    bool isNetworkInUse(const Network *network) const;
    /** @brief Messages décrivant les ports hôtes utilisés plusieurs fois. */
    QStringList portConflicts() const;
    /** @brief Vrai si le port hôte @p hostPort/@p protocol est utilisé plusieurs fois. */
    bool hasPortConflict(int hostPort, Protocol protocol) const;
    /** @brief Vrai si un autre conteneur que @p except porte déjà le nom @p name. */
    bool isContainerNameUsed(const QString &name, const Container *except = nullptr) const;
    /** @brief Vérifie un nom de ressource (lettres, chiffres, « _ . - », commence par un alphanumérique). */
    static bool isValidName(const QString &name);

    // --- Mises à jour venant du runtime ---
    void updateState(const QString &id, State state);
    void updateStats(const QString &id, double cpu, double memory);

signals:
    /** @brief Une ressource a été modifiée. */
    void resourceChanged(Resource *resource);
    /** @brief Les statistiques d'un conteneur ont changé. */
    void statsChanged(Container *container);
    /** @brief Le contenu du projet a changé (ajout, suppression, modification). */
    void projectChanged();

private:
    Resource *resourceAt(int category, int row) const;
    int categoryOf(const Resource *resource) const;
    void emitCategoryChanged(int category);
    void deleteAll();

    QList<Stack *> m_stacks;
    QList<Image *> m_images;
    QList<Volume *> m_volumes;
    QList<Network *> m_networks;
};

#endif // PROJECTMODEL_H
