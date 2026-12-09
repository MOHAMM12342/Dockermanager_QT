#include "DockerCliRuntime.h"

#include <QProcess>

DockerCliRuntime::DockerCliRuntime(QObject *parent)
    : IContainerRuntime(parent)
    , m_process(new QProcess(this))
{
}

void DockerCliRuntime::start(const QString &id)
{
    if (run({QStringLiteral("start"), id})) {
        emit stateChanged(id, State::Running);
    }
}

void DockerCliRuntime::stop(const QString &id)
{
    if (run({QStringLiteral("stop"), id})) {
        emit stateChanged(id, State::Stopped);
    }
}

void DockerCliRuntime::pause(const QString &id)
{
    if (run({QStringLiteral("pause"), id})) {
        emit stateChanged(id, State::Paused);
    }
}

void DockerCliRuntime::unpause(const QString &id)
{
    if (run({QStringLiteral("unpause"), id})) {
        emit stateChanged(id, State::Running);
    }
}

bool DockerCliRuntime::isAvailable() const
{
    QProcess probe;
    probe.start(QStringLiteral("docker"), {QStringLiteral("version")});
    return probe.waitForFinished(5000) && probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0;
}

QString DockerCliRuntime::name() const
{
    return tr("Docker");
}

bool DockerCliRuntime::run(const QStringList &args)
{
    m_process->start(QStringLiteral("docker"), args);
    if (!m_process->waitForStarted(3000)) {
        emit errorOccurred(tr("Impossible de lancer la commande docker."));
        return false;
    }
    if (!m_process->waitForFinished(15000)) {
        m_process->kill();
        emit errorOccurred(tr("docker %1 : délai dépassé.").arg(args.join(QLatin1Char(' '))));
        return false;
    }
    if (m_process->exitStatus() != QProcess::NormalExit || m_process->exitCode() != 0) {
        const QString details = QString::fromLocal8Bit(m_process->readAllStandardError()).trimmed();
        emit errorOccurred(tr("docker %1 : %2").arg(args.join(QLatin1Char(' ')), details));
        return false;
    }
    return true;
}
