#include "Stack.h"

#include "Container.h"

Stack::Stack(const QString &name)
    : Resource(name)
{
}

Stack::~Stack()
{
    qDeleteAll(m_containers);
}

QList<Container *> Stack::containers() const
{
    return m_containers;
}

void Stack::addContainer(Container *container)
{
    if (container != nullptr && !m_containers.contains(container)) {
        m_containers.append(container);
    }
}

void Stack::removeContainer(Container *container)
{
    if (m_containers.removeOne(container)) {
        delete container;
    }
}
