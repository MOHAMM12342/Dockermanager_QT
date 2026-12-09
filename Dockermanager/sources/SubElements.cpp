#include "SubElements.h"

// ---------------------------------------------------------------- EnvVar

EnvVar::EnvVar(const QString &key, const QString &value)
    : m_key(key)
    , m_value(value)
{
}

QString EnvVar::key() const
{
    return m_key;
}

void EnvVar::setKey(const QString &key)
{
    m_key = key;
}

QString EnvVar::value() const
{
    return m_value;
}

void EnvVar::setValue(const QString &value)
{
    m_value = value;
}

// ----------------------------------------------------------- PortMapping

PortMapping::PortMapping(int hostPort, int containerPort, Protocol protocol)
    : m_hostPort(hostPort)
    , m_containerPort(containerPort)
    , m_protocol(protocol)
{
}

int PortMapping::hostPort() const
{
    return m_hostPort;
}

void PortMapping::setHostPort(int port)
{
    m_hostPort = port;
}

int PortMapping::containerPort() const
{
    return m_containerPort;
}

void PortMapping::setContainerPort(int port)
{
    m_containerPort = port;
}

Protocol PortMapping::protocol() const
{
    return m_protocol;
}

void PortMapping::setProtocol(Protocol protocol)
{
    m_protocol = protocol;
}

bool PortMapping::isValid() const
{
    return m_hostPort >= 1 && m_hostPort <= 65535 && m_containerPort >= 1 && m_containerPort <= 65535;
}

// ----------------------------------------------------------- Healthcheck

Healthcheck::Healthcheck(const QString &command, int intervalSec)
    : m_command(command)
    , m_intervalSec(intervalSec)
{
}

QString Healthcheck::command() const
{
    return m_command;
}

void Healthcheck::setCommand(const QString &command)
{
    m_command = command;
}

int Healthcheck::intervalSec() const
{
    return m_intervalSec;
}

void Healthcheck::setIntervalSec(int seconds)
{
    m_intervalSec = seconds;
}
