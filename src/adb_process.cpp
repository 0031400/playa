#include "adb_process.hpp"
#include <algorithm>
#include <qobject.h>
#include <qprocess.h>
#include <qtmetamacros.h>
namespace playa::adb {

AdbProcess::AdbProcess(QObject *parent) : QObject(parent) {
  connect(&process_, &QProcess::started, this, &AdbProcess::started);
  connect(&process_, &QProcess::finished, this,
          [this](int exitCode, QProcess::ExitStatus) {
            emit finished(exitCode, process_.readAllStandardOutput(),
                          process_.readAllStandardError());
          });
  connect(&process_, &QProcess::errorOccurred, this,
          [this](QProcess::ProcessError) {
            emit errorOccurred(process_.errorString());
          });
}

void AdbProcess::setAdbPath(QString path) { adbPath_ = std::move(path); }
bool AdbProcess::isRunning() const {
  return process_.state() != QProcess::NotRunning;
}

void AdbProcess::execute(QStringList arguments) {
  if (isRunning()) {
    process_.kill();
    process_.waitForFinished(1000);
  }
  process_.start(adbPath_, arguments);
}

void AdbProcess::kill() {
  if (isRunning()) {
    process_.kill();
  }
}

void AdbProcess::devices() { execute({QStringLiteral("devies")}); }
void AdbProcess::push(QString serial, QString localPath, QString remotePath) {
  execute({QStringLiteral("-s"), serial, QStringLiteral("push"), localPath,
           remotePath});
}
void AdbProcess::reverse(QString serial, QString socketName,
                         quint16 localPort) {
  execute({QStringLiteral("-s"), serial, QStringLiteral("reverse"),
           QStringLiteral("localabstract:%1").arg(socketName),
           QStringLiteral("tcp:%1").arg(localPort)});
}
void AdbProcess::reverseRemove(QString serial, QString socketName) {

  execute({
      QStringLiteral("-s"),
      serial,
      QStringLiteral("reverse"),
      QStringLiteral("--remove"),
      QStringLiteral("localabstract:%1").arg(socketName),
  });
}
void AdbProcess::forward(QString serial, quint16 localPort,
                         QString socketName) {

  execute({
      QStringLiteral("-s"),
      serial,
      QStringLiteral("forward"),
      QStringLiteral("tcp:%1").arg(localPort),
      QStringLiteral("localabstract:%1").arg(socketName),
  });
}
void AdbProcess::forwardRemove(QString serial, quint16 localPort) {
  execute({
      QStringLiteral("-s"),
      serial,
      QStringLiteral("forward"),
      QStringLiteral("--remove"),
      QStringLiteral("tcp:%1").arg(localPort),
  });
}
} // namespace playa::adb