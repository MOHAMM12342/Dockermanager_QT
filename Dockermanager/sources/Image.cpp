#include "Image.h"

#include "SubElements.h"

#include <algorithm>

Image::Image(const QString &repository, const QString &tag, Image *parent)
    : Resource(repository)
    , m_repository(repository)
    , m_tag(tag)
{
    setParent(parent);
}

Image::~Image()
{
    if (m_parent != nullptr) {
        m_parent->m_children.removeAll(this);
    }
    for (Image *child : std::as_const(m_children)) {
        child->m_parent = nullptr;
    }
    qDeleteAll(m_env);
}

QString Image::displayName() const
{
    return QStringLiteral("%1:%2").arg(m_repository, m_tag);
}

void Image::setName(const QString &name)
{
    Resource::setName(name);
    m_repository = name;
}

QString Image::repository() const
{
    return m_repository;
}

void Image::setRepository(const QString &repository)
{
    setName(repository);
}

QString Image::tag() const
{
    return m_tag;
}

void Image::setTag(const QString &tag)
{
    m_tag = tag;
}

Image *Image::parent() const
{
    return m_parent;
}

bool Image::setParent(Image *p)
{
    if (p == m_parent) {
        return true;
    }
    if (wouldCreateCycle(p)) {
        return false;
    }
    if (m_parent != nullptr) {
        m_parent->m_children.removeAll(this);
    }
    m_parent = p;
    if (m_parent != nullptr) {
        m_parent->m_children.append(this);
    }
    return true;
}

QList<Image *> Image::getChildren() const
{
    return m_children;
}

bool Image::wouldCreateCycle(const Image *p) const
{
    for (const Image *ancestor = p; ancestor != nullptr; ancestor = ancestor->m_parent) {
        if (ancestor == this) {
            return true;
        }
    }
    return false;
}

const QList<EnvVar *> &Image::env() const
{
    return m_env;
}

void Image::addEnvVar(EnvVar *e)
{
    if (e != nullptr) {
        m_env.append(e);
    }
}

void Image::removeEnvVar(int index)
{
    if (index >= 0 && index < m_env.size()) {
        delete m_env.takeAt(index);
    }
}

QList<EnvVar *> Image::effectiveEnv() const
{
    QList<EnvVar *> result = m_parent != nullptr ? m_parent->effectiveEnv() : QList<EnvVar *>();
    for (EnvVar *own : m_env) {
        auto it = std::find_if(result.begin(), result.end(),
                               [own](const EnvVar *v) { return v->key() == own->key(); });
        if (it != result.end()) {
            *it = own;
        } else {
            result.append(own);
        }
    }
    return result;
}

bool Image::isInherited(const QString &key) const
{
    const QList<EnvVar *> effective = effectiveEnv();
    auto it = std::find_if(effective.cbegin(), effective.cend(),
                           [&key](const EnvVar *v) { return v->key() == key; });
    return it != effective.cend() && !m_env.contains(*it);
}

const Image *Image::ownerOf(const EnvVar *var) const
{
    for (const Image *image = this; image != nullptr; image = image->m_parent) {
        if (std::find(image->m_env.cbegin(), image->m_env.cend(), var) != image->m_env.cend()) {
            return image;
        }
    }
    return nullptr;
}

QList<int> Image::exposedPorts() const
{
    return m_exposedPorts;
}

void Image::setExposedPorts(const QList<int> &ports)
{
    m_exposedPorts = ports;
}

QList<int> Image::effectiveExposedPorts() const
{
    QList<int> result = m_parent != nullptr ? m_parent->effectiveExposedPorts() : QList<int>();
    result.append(m_exposedPorts);
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}
