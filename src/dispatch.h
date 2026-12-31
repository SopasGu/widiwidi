#pragma once

#include <QJsonObject>
#include <QStringList>

class Store;
class Engine;

// One JSON command. Engine may be null in tests that only touch settings.
QJsonObject dispatch(Store &store, Engine *engine, const QJsonObject &request);

// The command line, in the same words the JSON socket accepts.
QJsonObject commandFromArguments(const QStringList &args, QString *error, bool *local);

int runService(int argc, char **argv);
int runCli(int argc, char **argv);
int runIndicator(int argc, char **argv);
int runGui(int argc, char **argv);
