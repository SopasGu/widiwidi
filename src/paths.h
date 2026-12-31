#pragma once

#include <QString>

// Config, models, and the control socket. Tests point these at temp directories
// with WIDIWIDI_CONFIG, WIDIWIDI_DATA, WIDIWIDI_RUNTIME, and WIDIWIDI_SOCKET.
namespace paths {

QString configDir();
QString dataDir();
QString modelsDir();
QString runtimeDir();
QString socketPath();
QString statusPath();

} // namespace paths
