#include "dispatch.h"

#include <QString>

int main(int argc, char *argv[]) {
    const QString first = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    if (first == "service")
        return runService(argc, argv);
    if (first == "indicator")
        return runIndicator(argc, argv);
    if (first.isEmpty() || first == "settings" || first == "open")
        return runGui(argc, argv);
    const int cli = runCli(argc, argv);
    // help, version, and skill install finish inside the CLI. settings is
    // handled above. A zero from an empty command list is not used.
    if (first == "help" || first == "--help" || first == "-h" || first == "version" || first == "--version" || first == "-v"
        || first == "skill")
        return cli;
    return cli;
}
