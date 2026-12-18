#ifndef DOCKERCLIRUNTIME_H
#define DOCKERCLIRUNTIME_H

#include "IContainerRuntime.h"

#include <QStringList>

class QProcess;

/**
 * @brief Moteur réel : pilote Docker en lançant la commande « docker » avec QProcess.
 *
 * Utilisé automatiquement si Docker est disponible sur la machine (sauf si
 * l'application est lancée avec --simulation) ; sinon ProjectFacade bascule
 * vers SimulatedRuntime.
 *
 * @author Mohammed Baddi
 */
class DockerCliRuntime : public IContainerRuntime
{
    Q_OBJECT

public:
    explicit DockerCliRuntime(QObject *parent = nullptr);

    void start(const QString &id) override;
    void stop(const QString &id) override;
    void pause(const QString &id) override;
    void unpause(const QString &id) override;
    bool isAvailable() const override;
    QString name() const override;

private:
    /**
     * @brief Exécute « docker <args> » et attend la fin.
     * @return true si la commande a réussi ; sinon émet errorOccurred().
     */
    bool run(const QStringList &args);

    QProcess *m_process = nullptr;
};

#endif // DOCKERCLIRUNTIME_H
