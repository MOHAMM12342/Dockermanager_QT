#include "Resource.h"

#include <QUuid>

Resource::Resource(const QString &name)
    : m_id(QUuid::createUuid().toString(QUuid::Id128).left(12))
    , m_name(name)
{
}

QString Resource::getId() const
{
    return m_id;
}

QString Resource::getName() const
{
    return m_name;
}

void Resource::setName(const QString &name)
{
    m_name = name;
}

QString Resource::displayName() const
{
    return m_name;
}

void Resource::setLabel(const QString &key, const QString &value)
{
    m_labels.insert(key, value);
}

QMap<QString, QString> Resource::labels() const
{
    return m_labels;
}
