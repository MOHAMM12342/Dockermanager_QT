#ifndef CONTAINER_H
#define CONTAINER_H

#include "Enums.h"
#include "Resource.h"

#include <QList>

class EnvVar;
class Healthcheck;
class Image;
class Mount;
class Network;
class PortMapping;

/**
 * @brief Conteneur Docker appartenant à une Stack.
 *
 * Il utilise exactement une Image, peut être attaché à plusieurs Network et
 * possède (composition) ses ports, variables, montages et son healthcheck
 * optionnel : ils sont détruits avec lui.
 *
 * @author NOM Prénom (à compléter)
 */
class Container : public Resource
{
public:
    Container(const QString &name, Image *image);
    /** @brief Détruit les ports, variables, montages et le healthcheck possédés. */
    ~Container() override;

    Kind kind() const override { return Kind::Container; }

    State state() const;
    void setState(State s);
    RestartPolicy restartPolicy() const;
    void setRestartPolicy(RestartPolicy policy);

    Image *image() const;
    void setImage(Image *img);

    double cpu() const;
    double memory() const;
    /** @brief Met à jour les statistiques (CPU en %, mémoire en Mo). */
    void setStats(double cpu, double memory);

    /** @brief Redirections de ports (possédées). */
    const QList<PortMapping *> &ports() const;
    /** @brief Ajoute une redirection ; le conteneur en devient propriétaire. */
    void addPort(PortMapping *p);
    /** @brief Supprime et détruit la redirection d'indice @p index. */
    void removePort(int index);

    /** @brief Variables définies dans le conteneur (possédées, surchargent celles de l'image). */
    const QList<EnvVar *> &env() const;
    /** @brief Ajoute une variable ; le conteneur en devient propriétaire. */
    void addEnvVar(EnvVar *e);
    /** @brief Supprime et détruit la variable d'indice @p index. */
    void removeEnvVar(int index);
    /** @brief Variables effectives : celles de l'image puis les surcharges du conteneur. */
    QList<EnvVar *> effectiveEnv() const;

    /** @brief Montages (possédés). */
    const QList<Mount *> &mounts() const;
    /** @brief Ajoute un montage ; le conteneur en devient propriétaire. */
    void addMount(Mount *m);
    /** @brief Supprime et détruit le montage d'indice @p index. */
    void removeMount(int index);

    /** @brief Healthcheck (0..1) ou nullptr. */
    Healthcheck *healthcheck() const;
    /** @brief Remplace le healthcheck (le conteneur en devient propriétaire) ; nullptr le supprime. */
    void setHealthcheck(Healthcheck *h);

    QList<Network *> networks() const;
    void attachNetwork(Network *n);
    void detachNetwork(Network *n);
    bool isAttachedTo(const Network *n) const;

private:
    State m_state = State::Created;
    RestartPolicy m_restartPolicy = RestartPolicy::No;
    Image *m_image = nullptr;            ///< Image utilisée (association 1, non possédée)
    QList<Network *> m_networks;         ///< Réseaux attachés (agrégation, non possédés)
    QList<PortMapping *> m_ports;        ///< Composition 0..*
    QList<EnvVar *> m_env;               ///< Composition 0..*
    QList<Mount *> m_mounts;             ///< Composition 0..*
    Healthcheck *m_healthcheck = nullptr; ///< Composition 0..1
    double m_cpu = 0.0;
    double m_memory = 0.0;
};

#endif // CONTAINER_H
