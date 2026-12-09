#include "Container.h"

#include "Image.h"
#include "Mount.h"
#include "SubElements.h"

#include <algorithm>

Container::Container(const QString &name, Image *image)
    : Resource(name)
    , m_image(image)
{
}

Container::~Container()
{
    qDeleteAll(m_ports);
    qDeleteAll(m_env);
    qDeleteAll(m_mounts);
    delete m_healthcheck;
}

State Container::state() const
{
    return m_state;
}

void Container::setState(State s)
{
    m_state = s;
    if (s != State::Running && s != State::Paused) {
        m_cpu = 0.0;
        m_memory = 0.0;
    }
}

RestartPolicy Container::restartPolicy() const
{
    return m_restartPolicy;
}

void Container::setRestartPolicy(RestartPolicy policy)
{
    m_restartPolicy = policy;
}

Image *Container::image() const
{
    return m_image;
}

void Container::setImage(Image *img)
{
    m_image = img;
}

double Container::cpu() const
{
    return m_cpu;
}

double Container::memory() const
{
    return m_memory;
}

void Container::setStats(double cpu, double memory)
{
    m_cpu = cpu;
    m_memory = memory;
}

const QList<PortMapping *> &Container::ports() const
{
    return m_ports;
}

void Container::addPort(PortMapping *p)
{
    if (p != nullptr) {
        m_ports.append(p);
    }
}

void Container::removePort(int index)
{
    if (index >= 0 && index < m_ports.size()) {
        delete m_ports.takeAt(index);
    }
}

const QList<EnvVar *> &Container::env() const
{
    return m_env;
}

void Container::addEnvVar(EnvVar *e)
{
    if (e != nullptr) {
        m_env.append(e);
    }
}

void Container::removeEnvVar(int index)
{
    if (index >= 0 && index < m_env.size()) {
        delete m_env.takeAt(index);
    }
}

QList<EnvVar *> Container::effectiveEnv() const
{
    QList<EnvVar *> result = m_image != nullptr ? m_image->effectiveEnv() : QList<EnvVar *>();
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

const QList<Mount *> &Container::mounts() const
{
    return m_mounts;
}

void Container::addMount(Mount *m)
{
    if (m != nullptr) {
        m_mounts.append(m);
    }
}

void Container::removeMount(int index)
{
    if (index >= 0 && index < m_mounts.size()) {
        delete m_mounts.takeAt(index);
    }
}

Healthcheck *Container::healthcheck() const
{
    return m_healthcheck;
}

void Container::setHealthcheck(Healthcheck *h)
{
    if (h != m_healthcheck) {
        delete m_healthcheck;
        m_healthcheck = h;
    }
}

QList<Network *> Container::networks() const
{
    return m_networks;
}

void Container::attachNetwork(Network *n)
{
    if (n != nullptr && !m_networks.contains(n)) {
        m_networks.append(n);
    }
}

void Container::detachNetwork(Network *n)
{
    m_networks.removeAll(n);
}

bool Container::isAttachedTo(const Network *n) const
{
    return std::find(m_networks.cbegin(), m_networks.cend(), n) != m_networks.cend();
}
