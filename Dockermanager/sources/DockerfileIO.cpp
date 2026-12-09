#include "DockerfileIO.h"

#include "Image.h"
#include "SubElements.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextStream>

namespace {

QString quoted(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString unquoted(QString value)
{
    value = value.trimmed();
    if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))) {
        value = value.mid(1, value.size() - 2);
        value.replace(QStringLiteral("\\\""), QStringLiteral("\"")).replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
    }
    return value;
}

/// Découpe « K=V K2="a b" » en paires clé/valeur.
QList<QPair<QString, QString>> keyValuePairs(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("([A-Za-z_][A-Za-z0-9_.-]*)=(\"(?:[^\"\\\\]|\\\\.)*\"|\\S*)"));
    QList<QPair<QString, QString>> pairs;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto match = it.next();
        pairs.append({match.captured(1), unquoted(match.captured(2))});
    }
    return pairs;
}

} // namespace

bool DockerfileIO::exportImage(Image *img, const QString &path) const
{
    if (img == nullptr) {
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&file);
    out << "# Image: " << img->displayName() << "\n";
    out << "FROM " << (img->parent() != nullptr ? img->parent()->displayName() : QStringLiteral("scratch")) << "\n";
    const QMap<QString, QString> labels = img->labels();
    for (auto it = labels.cbegin(); it != labels.cend(); ++it) {
        if (it.key() != QLatin1String(FromLabel)) {
            out << "LABEL " << it.key() << "=" << quoted(it.value()) << "\n";
        }
    }
    for (const EnvVar *var : img->env()) {
        out << "ENV " << var->key() << "=" << quoted(var->value()) << "\n";
    }
    if (!img->exposedPorts().isEmpty()) {
        QStringList ports;
        for (int port : img->exposedPorts()) {
            ports.append(QString::number(port));
        }
        out << "EXPOSE " << ports.join(QLatin1Char(' ')) << "\n";
    }
    out.flush();
    return file.commit();
}

Image *DockerfileIO::importImage(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return nullptr;
    }
    QString repository = QFileInfo(path).completeBaseName().toLower();
    QString tag = QStringLiteral("latest");
    QString from;
    QList<QPair<QString, QString>> env;
    QList<QPair<QString, QString>> labels;
    QList<int> exposed;

    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(QLatin1String("# Image:"))) {
            const QString ref = line.mid(8).trimmed();
            const int colon = ref.lastIndexOf(QLatin1Char(':'));
            repository = colon > 0 ? ref.left(colon) : ref;
            tag = colon > 0 ? ref.mid(colon + 1) : QStringLiteral("latest");
            continue;
        }
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int space = line.indexOf(QLatin1Char(' '));
        const QString instruction = line.left(space).toUpper();
        const QString args = space > 0 ? line.mid(space + 1).trimmed() : QString();
        if (instruction == QLatin1String("FROM")) {
            from = args.section(QLatin1Char(' '), 0, 0);
        } else if (instruction == QLatin1String("ENV")) {
            if (args.contains(QLatin1Char('='))) {
                env.append(keyValuePairs(args));
            } else { // ancienne syntaxe « ENV CLE valeur »
                env.append({args.section(QLatin1Char(' '), 0, 0), unquoted(args.section(QLatin1Char(' '), 1))});
            }
        } else if (instruction == QLatin1String("LABEL")) {
            labels.append(keyValuePairs(args));
        } else if (instruction == QLatin1String("EXPOSE")) {
            for (const QString &port : args.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                const int value = port.section(QLatin1Char('/'), 0, 0).toInt();
                if (value >= 1 && value <= 65535 && !exposed.contains(value)) {
                    exposed.append(value);
                }
            }
        }
    }
    if (from.isEmpty()) {
        return nullptr;
    }

    auto *img = new Image(repository, tag);
    for (const auto &pair : std::as_const(env)) {
        img->addEnvVar(new EnvVar(pair.first, pair.second));
    }
    for (const auto &pair : std::as_const(labels)) {
        img->setLabel(pair.first, pair.second);
    }
    img->setExposedPorts(exposed);
    if (from != QLatin1String("scratch")) {
        img->setLabel(QLatin1String(FromLabel), from);
    }
    return img;
}
