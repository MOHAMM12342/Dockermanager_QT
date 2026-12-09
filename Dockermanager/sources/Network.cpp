#include "Network.h"

#include <QStringList>

Network::Network(const QString &name, const QString &subnet, const QString &driver)
    : Resource(name)
    , m_driver(driver)
    , m_subnet(subnet)
{
}

QString Network::driver() const
{
    return m_driver;
}

void Network::setDriver(const QString &driver)
{
    m_driver = driver;
}

QString Network::subnet() const
{
    return m_subnet;
}

void Network::setSubnet(const QString &subnet)
{
    m_subnet = subnet;
}

bool Network::isValidSubnet() const
{
    return m_subnet.isEmpty() || isValidCidr(m_subnet);
}

bool Network::isValidCidr(const QString &text)
{
    const QStringList parts = text.trimmed().split(QLatin1Char('/'));
    if (parts.size() != 2) {
        return false;
    }
    bool ok = false;
    const int prefix = parts.at(1).toInt(&ok);
    if (!ok || prefix < 0 || prefix > 32) {
        return false;
    }
    const QStringList octets = parts.at(0).split(QLatin1Char('.'));
    if (octets.size() != 4) {
        return false;
    }
    for (const QString &octet : octets) {
        const int value = octet.toInt(&ok);
        if (!ok || octet.isEmpty() || value < 0 || value > 255) {
            return false;
        }
    }
    return true;
}
