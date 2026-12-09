#include "SimulatedRuntime.h"

#include <QRandomGenerator>

SimulatedRuntime::SimulatedRuntime(QObject *parent)
    : IContainerRuntime(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &SimulatedRuntime::tick);
    m_timer.start(1000);
}

void SimulatedRuntime::start(const QString &id)
{
    setState(id, State::Running);
}

void SimulatedRuntime::stop(const QString &id)
{
    setState(id, State::Stopped);
}

void SimulatedRuntime::pause(const QString &id)
{
    setState(id, State::Paused);
}

void SimulatedRuntime::unpause(const QString &id)
{
    setState(id, State::Running);
}

bool SimulatedRuntime::isAvailable() const
{
    return true;
}

QString SimulatedRuntime::name() const
{
    return tr("simulation");
}

void SimulatedRuntime::setState(const QString &id, State state)
{
    m_states.insert(id, state);
    emit stateChanged(id, state);
}

void SimulatedRuntime::tick()
{
    QRandomGenerator *random = QRandomGenerator::global();
    for (auto it = m_states.cbegin(); it != m_states.cend(); ++it) {
        if (it.value() == State::Running) {
            const double cpu = 1.0 + random->generateDouble() * 60.0;
            const double memory = 30.0 + random->generateDouble() * 470.0;
            emit statsChanged(it.key(), cpu, memory);
        }
    }
}
