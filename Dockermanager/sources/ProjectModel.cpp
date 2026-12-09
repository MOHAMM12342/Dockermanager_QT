#include "ProjectModel.h"

#include "Container.h"
#include "Image.h"
#include "Mount.h"
#include "Network.h"
#include "Stack.h"
#include "SubElements.h"
#include "Volume.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QHash>
#include <QRegularExpression>

#include <algorithm>

namespace {

// Adresses servant d'internalPointer pour les quatre nœuds catégories.
int s_categoryTags[ProjectModel::CategoryCount] = {};

bool categoryFromPointer(const void *pointer, int *category)
{
    for (int i = 0; i < ProjectModel::CategoryCount; ++i) {
        if (pointer == &s_categoryTags[i]) {
            *category = i;
            return true;
        }
    }
    return false;
}

QString categoryName(int category)
{
    switch (category) {
    case ProjectModel::Stacks:
        return ProjectModel::tr("Stacks");
    case ProjectModel::Images:
        return ProjectModel::tr("Images");
    case ProjectModel::Volumes:
        return ProjectModel::tr("Volumes");
    case ProjectModel::Networks:
        return ProjectModel::tr("Réseaux");
    default:
        return {};
    }
}

template<typename T>
bool removeFromList(QList<T *> &list, T *item)
{
    return list.removeOne(item);
}

} // namespace

ProjectModel::ProjectModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

ProjectModel::~ProjectModel()
{
    deleteAll();
}

// ===================================================== QAbstractItemModel

QModelIndex ProjectModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!hasIndex(row, column, parent)) {
        return {};
    }
    if (!parent.isValid()) {
        return createIndex(row, column, &s_categoryTags[row]);
    }
    int category = 0;
    if (categoryFromPointer(parent.internalPointer(), &category)) {
        Resource *resource = resourceAt(category, row);
        return resource != nullptr ? createIndex(row, column, resource) : QModelIndex();
    }
    auto *resource = static_cast<Resource *>(parent.internalPointer());
    if (resource->kind() == Resource::Kind::Stack) {
        const QList<Container *> containers = static_cast<Stack *>(resource)->containers();
        if (row < containers.size()) {
            return createIndex(row, column, containers.at(row));
        }
    }
    return {};
}

QModelIndex ProjectModel::parent(const QModelIndex &child) const
{
    if (!child.isValid()) {
        return {};
    }
    int category = 0;
    if (categoryFromPointer(child.internalPointer(), &category)) {
        return {};
    }
    auto *resource = static_cast<Resource *>(child.internalPointer());
    if (resource->kind() == Resource::Kind::Container) {
        Stack *stack = stackOf(static_cast<Container *>(resource));
        return stack != nullptr ? createIndex(m_stacks.indexOf(stack), 0, stack) : QModelIndex();
    }
    return categoryIndex(static_cast<Category>(categoryOf(resource)));
}

int ProjectModel::rowCount(const QModelIndex &parent) const
{
    if (parent.column() > 0) {
        return 0;
    }
    if (!parent.isValid()) {
        return CategoryCount;
    }
    int category = 0;
    if (categoryFromPointer(parent.internalPointer(), &category)) {
        switch (category) {
        case Stacks:
            return static_cast<int>(m_stacks.size());
        case Images:
            return static_cast<int>(m_images.size());
        case Volumes:
            return static_cast<int>(m_volumes.size());
        case Networks:
            return static_cast<int>(m_networks.size());
        default:
            return 0;
        }
    }
    auto *resource = static_cast<Resource *>(parent.internalPointer());
    if (resource->kind() == Resource::Kind::Stack) {
        return static_cast<int>(static_cast<Stack *>(resource)->containers().size());
    }
    return 0;
}

int ProjectModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 1;
}

QVariant ProjectModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) {
        return {};
    }
    int category = 0;
    if (categoryFromPointer(index.internalPointer(), &category)) {
        if (role == Qt::DisplayRole) {
            return QStringLiteral("%1 (%2)").arg(categoryName(category)).arg(rowCount(index));
        }
        if (role == Qt::FontRole) {
            QFont font;
            font.setBold(true);
            return font;
        }
        if (role == SearchRole) {
            return QString();
        }
        return {};
    }

    const Resource *resource = static_cast<Resource *>(index.internalPointer());
    const auto *container = resource->kind() == Resource::Kind::Container
                                ? static_cast<const Container *>(resource)
                                : nullptr;
    switch (role) {
    case Qt::DisplayRole:
        if (container != nullptr) {
            return QStringLiteral("%1  [%2]").arg(container->getName(), toString(container->state()));
        }
        return resource->displayName();
    case Qt::EditRole:
        return resource->getName();
    case SearchRole:
        return resource->displayName();
    case Qt::ToolTipRole:
        return tr("Identifiant : %1").arg(resource->getId());
    case Qt::ForegroundRole:
        if (container != nullptr) {
            switch (container->state()) {
            case State::Running:
                return QBrush(QColor(0, 130, 0));
            case State::Paused:
                return QBrush(QColor(200, 120, 0));
            case State::Stopped:
                return QBrush(Qt::gray);
            case State::Created:
                break;
            }
        }
        return {};
    default:
        return {};
    }
}

bool ProjectModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    Resource *resource = resourceFromIndex(index);
    if (resource == nullptr || role != Qt::EditRole) {
        return false;
    }
    const QString name = value.toString().trimmed();
    if (!isValidName(name)) {
        return false;
    }
    if (resource->kind() == Resource::Kind::Container
        && isContainerNameUsed(name, static_cast<Container *>(resource))) {
        return false; // le runtime identifie les conteneurs par leur nom
    }
    resource->setName(name);
    emit dataChanged(index, index);
    emit resourceChanged(resource);
    emit projectChanged();
    return true;
}

Qt::ItemFlags ProjectModel::flags(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }
    if (resourceFromIndex(index) == nullptr) {
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

QVariant ProjectModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (section == 0 && orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        return tr("Projet");
    }
    return {};
}

// ============================================================ Navigation

Resource *ProjectModel::resourceFromIndex(const QModelIndex &index) const
{
    if (!index.isValid() || index.model() != this) {
        return nullptr;
    }
    int category = 0;
    if (categoryFromPointer(index.internalPointer(), &category)) {
        return nullptr;
    }
    return static_cast<Resource *>(index.internalPointer());
}

QModelIndex ProjectModel::indexOf(Resource *resource) const
{
    if (resource == nullptr) {
        return {};
    }
    qsizetype row = -1;
    switch (resource->kind()) {
    case Resource::Kind::Container: {
        Stack *stack = stackOf(static_cast<Container *>(resource));
        if (stack == nullptr) {
            return {};
        }
        row = stack->containers().indexOf(static_cast<Container *>(resource));
        break;
    }
    case Resource::Kind::Stack:
        row = m_stacks.indexOf(static_cast<Stack *>(resource));
        break;
    case Resource::Kind::Image:
        row = m_images.indexOf(static_cast<Image *>(resource));
        break;
    case Resource::Kind::Volume:
        row = m_volumes.indexOf(static_cast<Volume *>(resource));
        break;
    case Resource::Kind::Network:
        row = m_networks.indexOf(static_cast<Network *>(resource));
        break;
    }
    return row < 0 ? QModelIndex() : createIndex(static_cast<int>(row), 0, resource);
}

QModelIndex ProjectModel::categoryIndex(Category category) const
{
    return createIndex(category, 0, &s_categoryTags[category]);
}

Resource *ProjectModel::resourceAt(int category, int row) const
{
    switch (category) {
    case Stacks:
        return row < m_stacks.size() ? m_stacks.at(row) : nullptr;
    case Images:
        return row < m_images.size() ? m_images.at(row) : nullptr;
    case Volumes:
        return row < m_volumes.size() ? m_volumes.at(row) : nullptr;
    case Networks:
        return row < m_networks.size() ? m_networks.at(row) : nullptr;
    default:
        return nullptr;
    }
}

int ProjectModel::categoryOf(const Resource *resource) const
{
    switch (resource->kind()) {
    case Resource::Kind::Stack:
    case Resource::Kind::Container:
        return Stacks;
    case Resource::Kind::Image:
        return Images;
    case Resource::Kind::Volume:
        return Volumes;
    case Resource::Kind::Network:
        return Networks;
    }
    return Stacks;
}

void ProjectModel::emitCategoryChanged(int category)
{
    const QModelIndex idx = categoryIndex(static_cast<Category>(category));
    emit dataChanged(idx, idx);
}

// ============================================== Gestion des ressources

bool ProjectModel::add(Resource *resource)
{
    if (resource == nullptr || resource->kind() == Resource::Kind::Container) {
        return false;
    }
    const int category = categoryOf(resource);
    const int row = rowCount(categoryIndex(static_cast<Category>(category)));
    beginInsertRows(categoryIndex(static_cast<Category>(category)), row, row);
    switch (resource->kind()) {
    case Resource::Kind::Stack:
        m_stacks.append(static_cast<Stack *>(resource));
        break;
    case Resource::Kind::Image:
        m_images.append(static_cast<Image *>(resource));
        break;
    case Resource::Kind::Volume:
        m_volumes.append(static_cast<Volume *>(resource));
        break;
    case Resource::Kind::Network:
        m_networks.append(static_cast<Network *>(resource));
        break;
    case Resource::Kind::Container:
        break;
    }
    endInsertRows();
    emitCategoryChanged(category);
    emit projectChanged();
    return true;
}

bool ProjectModel::addContainer(Stack *stack, Container *container)
{
    if (stack == nullptr || container == nullptr || !m_stacks.contains(stack)) {
        return false;
    }
    const QModelIndex stackIndex = indexOf(stack);
    const int row = static_cast<int>(stack->containers().size());
    beginInsertRows(stackIndex, row, row);
    stack->addContainer(container);
    endInsertRows();
    emit projectChanged();
    return true;
}

bool ProjectModel::remove(Resource *resource, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    auto isActive = [](const Container *c) {
        return c->state() == State::Running || c->state() == State::Paused;
    };

    const QModelIndex index = indexOf(resource);
    if (!index.isValid()) {
        return fail(tr("Élément introuvable."));
    }
    const int row = index.row();
    const QModelIndex parentIndex = index.parent();

    switch (resource->kind()) {
    case Resource::Kind::Container: {
        auto *container = static_cast<Container *>(resource);
        if (isActive(container)) {
            return fail(tr("Le conteneur « %1 » est actif : arrêtez-le avant de le supprimer.")
                            .arg(container->getName()));
        }
        Stack *stack = stackOf(container);
        beginRemoveRows(parentIndex, row, row);
        stack->removeContainer(container);
        endRemoveRows();
        break;
    }
    case Resource::Kind::Stack: {
        auto *stack = static_cast<Stack *>(resource);
        for (const Container *c : stack->containers()) {
            if (isActive(c)) {
                return fail(tr("La stack « %1 » contient des conteneurs actifs.").arg(stack->getName()));
            }
        }
        beginRemoveRows(parentIndex, row, row);
        removeFromList(m_stacks, stack);
        endRemoveRows();
        delete stack;
        break;
    }
    case Resource::Kind::Image: {
        auto *image = static_cast<Image *>(resource);
        if (!image->getChildren().isEmpty()) {
            return fail(tr("L'image « %1 » a des images dérivées : suppression refusée.")
                            .arg(image->displayName()));
        }
        if (isImageInUse(image)) {
            return fail(tr("L'image « %1 » est utilisée par un conteneur : suppression refusée.")
                            .arg(image->displayName()));
        }
        beginRemoveRows(parentIndex, row, row);
        removeFromList(m_images, image);
        endRemoveRows();
        delete image;
        break;
    }
    case Resource::Kind::Volume: {
        auto *volume = static_cast<Volume *>(resource);
        if (isVolumeInUse(volume)) {
            return fail(tr("Le volume « %1 » est monté dans un conteneur : suppression refusée.")
                            .arg(volume->getName()));
        }
        beginRemoveRows(parentIndex, row, row);
        removeFromList(m_volumes, volume);
        endRemoveRows();
        delete volume;
        break;
    }
    case Resource::Kind::Network: {
        auto *network = static_cast<Network *>(resource);
        if (isNetworkInUse(network)) {
            return fail(tr("Le réseau « %1 » est utilisé par un conteneur : détachez-le d'abord.")
                            .arg(network->getName()));
        }
        beginRemoveRows(parentIndex, row, row);
        removeFromList(m_networks, network);
        endRemoveRows();
        delete network;
        break;
    }
    }
    for (int c = 0; c < CategoryCount; ++c) {
        emitCategoryChanged(c);
    }
    emit projectChanged();
    return true;
}

Resource *ProjectModel::findById(const QString &id) const
{
    for (Stack *stack : m_stacks) {
        if (stack->getId() == id) {
            return stack;
        }
        for (Container *container : stack->containers()) {
            if (container->getId() == id) {
                return container;
            }
        }
    }
    for (Image *image : m_images) {
        if (image->getId() == id) {
            return image;
        }
    }
    for (Volume *volume : m_volumes) {
        if (volume->getId() == id) {
            return volume;
        }
    }
    for (Network *network : m_networks) {
        if (network->getId() == id) {
            return network;
        }
    }
    return nullptr;
}

void ProjectModel::deleteAll()
{
    // Les conteneurs référencent images, volumes et réseaux : on les détruit en premier.
    qDeleteAll(m_stacks);
    m_stacks.clear();
    qDeleteAll(m_images);
    m_images.clear();
    qDeleteAll(m_volumes);
    m_volumes.clear();
    qDeleteAll(m_networks);
    m_networks.clear();
}

void ProjectModel::clear()
{
    beginResetModel();
    deleteAll();
    endResetModel();
    emit projectChanged();
}

void ProjectModel::loadDemo()
{
    beginResetModel();
    deleteAll();

    auto *ubuntu = new Image(QStringLiteral("ubuntu"), QStringLiteral("22.04"));
    ubuntu->addEnvVar(new EnvVar(QStringLiteral("LANG"), QStringLiteral("C.UTF-8")));
    auto *nginx = new Image(QStringLiteral("nginx"), QStringLiteral("1.25"), ubuntu);
    nginx->addEnvVar(new EnvVar(QStringLiteral("NGINX_VERSION"), QStringLiteral("1.25")));
    nginx->setExposedPorts({80});
    auto *webapp = new Image(QStringLiteral("webapp"), QStringLiteral("1.0"), nginx);
    webapp->addEnvVar(new EnvVar(QStringLiteral("APP_ENV"), QStringLiteral("production")));
    auto *postgres = new Image(QStringLiteral("postgres"), QStringLiteral("16"));
    postgres->addEnvVar(new EnvVar(QStringLiteral("PGDATA"), QStringLiteral("/var/lib/postgresql/data")));
    postgres->setExposedPorts({5432});
    auto *redis = new Image(QStringLiteral("redis"), QStringLiteral("7"));
    redis->setExposedPorts({6379});
    m_images = {ubuntu, nginx, webapp, postgres, redis};

    auto *dbData = new Volume(QStringLiteral("db-data"));
    m_volumes = {dbData};

    auto *frontend = new Network(QStringLiteral("frontend"), QStringLiteral("172.20.0.0/16"));
    auto *backend = new Network(QStringLiteral("backend"), QStringLiteral("172.21.0.0/16"));
    m_networks = {frontend, backend};

    auto *shop = new Stack(QStringLiteral("webshop"));
    auto *web = new Container(QStringLiteral("web"), webapp);
    web->setRestartPolicy(RestartPolicy::Always);
    web->addPort(new PortMapping(8080, 80));
    web->addEnvVar(new EnvVar(QStringLiteral("APP_ENV"), QStringLiteral("staging")));
    web->addMount(new BindMount(QStringLiteral("./html"), QStringLiteral("/usr/share/nginx/html"), true));
    web->attachNetwork(frontend);
    web->attachNetwork(backend);
    shop->addContainer(web);

    auto *db = new Container(QStringLiteral("db"), postgres);
    db->setRestartPolicy(RestartPolicy::OnFailure);
    db->addPort(new PortMapping(5432, 5432));
    db->addEnvVar(new EnvVar(QStringLiteral("POSTGRES_PASSWORD"), QStringLiteral("secret")));
    db->addMount(new VolumeMount(dbData, QStringLiteral("/var/lib/postgresql/data")));
    db->setHealthcheck(new Healthcheck(QStringLiteral("pg_isready -U postgres"), 10));
    db->attachNetwork(backend);
    shop->addContainer(db);

    auto *tools = new Stack(QStringLiteral("outils"));
    auto *cache = new Container(QStringLiteral("cache"), redis);
    cache->addPort(new PortMapping(6379, 6379));
    cache->addMount(new TmpfsMount(64, QStringLiteral("/tmp")));
    cache->attachNetwork(backend);
    tools->addContainer(cache);
    m_stacks = {shop, tools};

    endResetModel();
    emit projectChanged();
}

void ProjectModel::notifyChanged(Resource *resource)
{
    const QModelIndex idx = indexOf(resource);
    if (idx.isValid()) {
        emit dataChanged(idx, idx);
    }
    emit resourceChanged(resource);
    emit projectChanged();
}

QList<Stack *> ProjectModel::stacks() const
{
    return m_stacks;
}

QList<Image *> ProjectModel::images() const
{
    return m_images;
}

QList<Volume *> ProjectModel::volumes() const
{
    return m_volumes;
}

QList<Network *> ProjectModel::networks() const
{
    return m_networks;
}

QList<Container *> ProjectModel::allContainers() const
{
    QList<Container *> result;
    for (Stack *stack : m_stacks) {
        result.append(stack->containers());
    }
    return result;
}

Stack *ProjectModel::stackOf(const Container *container) const
{
    for (Stack *stack : m_stacks) {
        const QList<Container *> containers = stack->containers();
        if (std::find(containers.cbegin(), containers.cend(), container) != containers.cend()) {
            return stack;
        }
    }
    return nullptr;
}

bool ProjectModel::isContainerNameUsed(const QString &name, const Container *except) const
{
    const QList<Container *> containers = allContainers();
    return std::any_of(containers.cbegin(), containers.cend(), [&](const Container *c) {
        return c != except && c->getName() == name;
    });
}

int ProjectModel::resourceCount() const
{
    return static_cast<int>(m_stacks.size() + allContainers().size() + m_images.size()
                            + m_volumes.size() + m_networks.size());
}

// =================================================== Règles de cohérence

bool ProjectModel::isImageInUse(const Image *image) const
{
    const QList<Container *> containers = allContainers();
    return std::any_of(containers.cbegin(), containers.cend(),
                       [image](const Container *c) { return c->image() == image; });
}

bool ProjectModel::isVolumeInUse(const Volume *volume) const
{
    for (const Container *container : allContainers()) {
        for (const Mount *mount : container->mounts()) {
            const auto *vm = dynamic_cast<const VolumeMount *>(mount);
            if (vm != nullptr && vm->volume() == volume) {
                return true;
            }
        }
    }
    return false;
}

bool ProjectModel::isNetworkInUse(const Network *network) const
{
    const QList<Container *> containers = allContainers();
    return std::any_of(containers.cbegin(), containers.cend(),
                       [network](const Container *c) { return c->isAttachedTo(network); });
}

QStringList ProjectModel::portConflicts() const
{
    QHash<QString, QStringList> users;
    QStringList order;
    for (const Container *container : allContainers()) {
        for (const PortMapping *port : container->ports()) {
            const QString key = QStringLiteral("%1/%2").arg(port->hostPort()).arg(toString(port->protocol()));
            if (!users.contains(key)) {
                order.append(key);
            }
            users[key].append(container->getName());
        }
    }
    QStringList messages;
    for (const QString &key : std::as_const(order)) {
        if (users.value(key).size() > 1) {
            messages.append(tr("port %1 utilisé par %2").arg(key, users.value(key).join(QStringLiteral(", "))));
        }
    }
    return messages;
}

bool ProjectModel::hasPortConflict(int hostPort, Protocol protocol) const
{
    int count = 0;
    for (const Container *container : allContainers()) {
        for (const PortMapping *port : container->ports()) {
            if (port->hostPort() == hostPort && port->protocol() == protocol) {
                ++count;
            }
        }
    }
    return count > 1;
}

bool ProjectModel::isValidName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_.-]*$"));
    return re.match(name).hasMatch();
}

// ============================================ Mises à jour du runtime

void ProjectModel::updateState(const QString &id, State state)
{
    Resource *resource = findById(id);
    if (resource == nullptr || resource->kind() != Resource::Kind::Container) {
        return;
    }
    auto *container = static_cast<Container *>(resource);
    container->setState(state);
    notifyChanged(container);
    emit statsChanged(container);
}

void ProjectModel::updateStats(const QString &id, double cpu, double memory)
{
    Resource *resource = findById(id);
    if (resource == nullptr || resource->kind() != Resource::Kind::Container) {
        return;
    }
    auto *container = static_cast<Container *>(resource);
    container->setStats(cpu, memory);
    emit statsChanged(container);
}
