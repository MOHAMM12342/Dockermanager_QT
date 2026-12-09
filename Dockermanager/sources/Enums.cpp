#include "Enums.h"

#include <QCoreApplication>

QString toString(State state)
{
    switch (state) {
    case State::Created:
        return QCoreApplication::translate("Enums", "Créé");
    case State::Running:
        return QCoreApplication::translate("Enums", "En cours");
    case State::Paused:
        return QCoreApplication::translate("Enums", "En pause");
    case State::Stopped:
        return QCoreApplication::translate("Enums", "Arrêté");
    }
    return {};
}

QString toString(RestartPolicy policy)
{
    switch (policy) {
    case RestartPolicy::No:
        return QStringLiteral("no");
    case RestartPolicy::Always:
        return QStringLiteral("always");
    case RestartPolicy::OnFailure:
        return QStringLiteral("on-failure");
    }
    return {};
}

QString toString(Protocol protocol)
{
    return protocol == Protocol::UDP ? QStringLiteral("UDP") : QStringLiteral("TCP");
}

Protocol protocolFromString(const QString &text)
{
    return text.trimmed().compare(QStringLiteral("udp"), Qt::CaseInsensitive) == 0 ? Protocol::UDP
                                                                                   : Protocol::TCP;
}
