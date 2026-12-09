#ifndef NETWORK_H
#define NETWORK_H

#include "Resource.h"

/**
 * @brief Réseau Docker partagé auquel des conteneurs peuvent être attachés.
 * @author NOM Prénom (à compléter)
 */
class Network : public Resource
{
public:
    explicit Network(const QString &name, const QString &subnet = QString(),
                     const QString &driver = QStringLiteral("bridge"));

    QString driver() const;
    void setDriver(const QString &driver);
    QString subnet() const;
    void setSubnet(const QString &subnet);

    /** @brief Vrai si le sous-réseau est vide (non défini) ou au format CIDR IPv4 valide. */
    bool isValidSubnet() const;
    /** @brief Vérifie une notation CIDR IPv4 (ex. « 172.20.0.0/16 »). */
    static bool isValidCidr(const QString &text);

    Kind kind() const override { return Kind::Network; }

private:
    QString m_driver;
    QString m_subnet;
};

#endif // NETWORK_H
