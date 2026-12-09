#ifndef SUBELEMENTS_H
#define SUBELEMENTS_H

#include "Enums.h"

#include <QString>

/**
 * @file SubElements.h
 * @brief Petits objets valeur contenus dans un Container ou une Image :
 *        EnvVar, PortMapping et Healthcheck.
 */

/**
 * @brief Variable d'environnement (ENV) d'une image ou d'un conteneur.
 * @author NOM Prénom (à compléter)
 */
class EnvVar
{
public:
    EnvVar() = default;
    /** @brief Construit la variable @p key = @p value. */
    EnvVar(const QString &key, const QString &value);

    QString key() const;
    void setKey(const QString &key);
    QString value() const;
    void setValue(const QString &value);

private:
    QString m_key;
    QString m_value;
};

/**
 * @brief Redirection d'un port de l'hôte vers un port du conteneur.
 * @author NOM Prénom (à compléter)
 */
class PortMapping
{
public:
    PortMapping() = default;
    /** @brief Construit la redirection hostPort → containerPort. */
    PortMapping(int hostPort, int containerPort, Protocol protocol = Protocol::TCP);

    int hostPort() const;
    void setHostPort(int port);
    int containerPort() const;
    void setContainerPort(int port);
    Protocol protocol() const;
    void setProtocol(Protocol protocol);

    /** @brief Vrai si les deux ports sont dans l'intervalle 1..65535. */
    bool isValid() const;

private:
    int m_hostPort = 0;
    int m_containerPort = 0;
    Protocol m_protocol = Protocol::TCP;
};

/**
 * @brief Commande de vérification de santé d'un conteneur (HEALTHCHECK).
 * @author NOM Prénom (à compléter)
 */
class Healthcheck
{
public:
    Healthcheck() = default;
    /** @brief Construit un healthcheck exécutant @p command toutes les @p intervalSec secondes. */
    Healthcheck(const QString &command, int intervalSec);

    QString command() const;
    void setCommand(const QString &command);
    int intervalSec() const;
    void setIntervalSec(int seconds);

private:
    QString m_command;
    int m_intervalSec = 30;
};

#endif // SUBELEMENTS_H
