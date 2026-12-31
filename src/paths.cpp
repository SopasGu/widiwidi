#include "paths.h"

#include <QDir>
#include <QStandardPaths>

namespace paths {
namespace {

QString under(const char *env, QStandardPaths::StandardLocation location, const QString &leaf) {
    if (const QString over = qEnvironmentVariable(env); !over.isEmpty())
        return over;
    const QString base = QStandardPaths::writableLocation(location);
    return base + "/" + leaf;
}

} // namespace

QString configDir() { return under("WIDIWIDI_CONFIG", QStandardPaths::ConfigLocation, "widiwidi"); }

QString dataDir() { return under("WIDIWIDI_DATA", QStandardPaths::GenericDataLocation, "widiwidi"); }

QString modelsDir() { return dataDir() + "/models"; }

QString runtimeDir() {
    if (const QString over = qEnvironmentVariable("WIDIWIDI_RUNTIME"); !over.isEmpty())
        return over;
    const QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return (base.isEmpty() ? QString("/tmp") : base) + "/widiwidi";
}

QString socketPath() {
    if (const QString over = qEnvironmentVariable("WIDIWIDI_SOCKET"); !over.isEmpty())
        return over;
    return runtimeDir() + "/control.sock";
}

QString statusPath() { return runtimeDir() + "/status.json"; }

} // namespace paths
