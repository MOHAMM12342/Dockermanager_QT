#ifndef SIMULATEDRUNTIME_H
#define SIMULATEDRUNTIME_H

#include "IContainerRuntime.h"

#include <QMap>
#include <QTimer>

/**
 * @brief Moteur simulé : aucun Docker requis.
 *
 * Les changements d'état sont immédiats ; toutes les secondes, des
 * statistiques CPU/mémoire aléatoires sont émises pour les conteneurs actifs.
 *
 * @author NOM Prénom (à compléter)
 */
class SimulatedRuntime : public IContainerRuntime
{
    Q_OBJECT

public:
    explicit SimulatedRuntime(QObject *parent = nullptr);

    void start(const QString &id) override;
    void stop(const QString &id) override;
    void pause(const QString &id) override;
    void unpause(const QString &id) override;
    bool isAvailable() const override;
    QString name() const override;

private slots:
    /** @brief Génère les statistiques des conteneurs en cours d'exécution. */
    void tick();

private:
    void setState(const QString &id, State state);

    QTimer m_timer;
    QMap<QString, State> m_states;
};

#endif // SIMULATEDRUNTIME_H
