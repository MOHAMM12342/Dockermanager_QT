#include "ComposeExporter.h"

#include "Container.h"
#include "Image.h"
#include "Mount.h"
#include "Network.h"
#include "Stack.h"
#include "SubElements.h"
#include "Volume.h"

#include <QSaveFile>
#include <QTextStream>

namespace {

/// Chaîne YAML entre guillemets doubles.
QString yaml(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

} // namespace

bool ComposeExporter::exportStack(Stack *s, const QString &path) const
{
    if (s == nullptr) {
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&file);
    QList<Volume *> usedVolumes;
    QList<Network *> usedNetworks;

    out << "# Stack « " << s->getName() << " » exportée par Dockermanager\n";
    out << "name: " << yaml(s->getName()) << "\n";
    out << "services:\n";
    for (const Container *c : s->containers()) {
        out << "  " << c->getName() << ":\n";
        if (c->image() != nullptr) {
            out << "    image: " << yaml(c->image()->displayName()) << "\n";
        }
        if (c->restartPolicy() != RestartPolicy::No) {
            out << "    restart: " << toString(c->restartPolicy()) << "\n";
        }
        if (!c->ports().isEmpty()) {
            out << "    ports:\n";
            for (const PortMapping *p : c->ports()) {
                QString mapping = QStringLiteral("%1:%2").arg(p->hostPort()).arg(p->containerPort());
                if (p->protocol() == Protocol::UDP) {
                    mapping += QStringLiteral("/udp");
                }
                out << "      - " << yaml(mapping) << "\n";
            }
        }
        if (!c->env().isEmpty()) { // les variables de l'image sont déjà dans l'image
            out << "    environment:\n";
            for (const EnvVar *var : c->env()) {
                out << "      " << var->key() << ": " << yaml(var->value()) << "\n";
            }
        }
        QStringList volumeLines;
        QStringList tmpfsLines;
        for (const Mount *mount : c->mounts()) {
            const QString suffix = mount->isReadOnly() ? QStringLiteral(":ro") : QString();
            if (const auto *bind = dynamic_cast<const BindMount *>(mount)) {
                volumeLines.append(bind->hostPath() + QLatin1Char(':') + mount->target() + suffix);
            } else if (const auto *vm = dynamic_cast<const VolumeMount *>(mount)) {
                if (vm->volume() != nullptr) {
                    volumeLines.append(vm->volume()->getName() + QLatin1Char(':') + mount->target() + suffix);
                    if (!usedVolumes.contains(vm->volume())) {
                        usedVolumes.append(vm->volume());
                    }
                }
            } else if (const auto *tmpfs = dynamic_cast<const TmpfsMount *>(mount)) {
                tmpfsLines.append(QStringLiteral("%1:size=%2m").arg(mount->target()).arg(tmpfs->sizeMb()));
            }
        }
        if (!volumeLines.isEmpty()) {
            out << "    volumes:\n";
            for (const QString &line : std::as_const(volumeLines)) {
                out << "      - " << yaml(line) << "\n";
            }
        }
        if (!tmpfsLines.isEmpty()) {
            out << "    tmpfs:\n";
            for (const QString &line : std::as_const(tmpfsLines)) {
                out << "      - " << yaml(line) << "\n";
            }
        }
        if (!c->networks().isEmpty()) {
            out << "    networks:\n";
            for (Network *n : c->networks()) {
                out << "      - " << n->getName() << "\n";
                if (!usedNetworks.contains(n)) {
                    usedNetworks.append(n);
                }
            }
        }
        if (const Healthcheck *h = c->healthcheck()) {
            out << "    healthcheck:\n";
            out << "      test: [\"CMD-SHELL\", " << yaml(h->command()) << "]\n";
            out << "      interval: " << h->intervalSec() << "s\n";
        }
    }
    if (!usedVolumes.isEmpty()) {
        out << "volumes:\n";
        for (const Volume *v : std::as_const(usedVolumes)) {
            out << "  " << v->getName() << ":\n";
            out << "    driver: " << v->driver() << "\n";
        }
    }
    if (!usedNetworks.isEmpty()) {
        out << "networks:\n";
        for (const Network *n : std::as_const(usedNetworks)) {
            out << "  " << n->getName() << ":\n";
            out << "    driver: " << n->driver() << "\n";
            if (!n->subnet().isEmpty()) {
                out << "    ipam:\n      config:\n        - subnet: " << n->subnet() << "\n";
            }
        }
    }
    out.flush();
    return file.commit();
}
