#include "scrcpy_server.hpp"
#include "adb_process.hpp"
#include <algorithm>
#include <qcontainerfwd.h>
#include <qobject.h>
#include <qstringview.h>
#include <qtmetamacros.h>

namespace playa::scrcpy {

ScrcpyServer::ScrcpyServer(QObject *parent) : QObject(parent) {
  connect(&adb_, &playa::adb::AdbProcess::finished, this,
          &ScrcpyServer::onAdbFinished);
  connect(&adb_, &playa::adb::AdbProcess::errorOccurred, this,
          &ScrcpyServer::failed);
  connect(&serverProcess_, &playa::adb::AdbProcess::started, this, [this]() {
    step_ = Step::running;
    emit started();
  });
  connect(&serverProcess_, &playa::adb::AdbProcess::finished, this,
          [this](int, QByteArray, QByteArray) {
            step_ = Step::idle;
            emit stopped();
          });
  connect(&serverProcess_, &playa::adb::AdbProcess::errorOccurred, this,
          &ScrcpyServer::failed);
}

void ScrcpyServer::start(ServerOptions options) {
  options_ = std::move(options);
  adb_.setAdbPath(options_.adbPath);
  serverProcess_.setAdbPath(options_.adbPath);
  step_ = Step::pushServer;
  runCurrentStep();
}

void ScrcpyServer::stop() {
  const bool hadSession = step_ != Step::idle || serverProcess_.isRunning();

  serverProcess_.kill();
  if (hadSession && !options_.serial.isEmpty()) {
    adb_.reverseRemove(options_.serial, socketName());
  }
  step_ = Step::idle;
}
void ScrcpyServer::runCurrentStep() {
  switch (step_) {
  case Step::pushServer:
    adb_.push(options_.serial, options_.serverLocalPath,
              options_.serverRemotePath);
    break;
  case Step::enableReverse:
    adb_.reverse(options_.serial, socketName(), options_.localPort);
    break;
  case Step::executeServer:
    serverProcess_.execute(serverArguments());
    break;
  case Step::idle:
  case Step::running:
    break;
  }
}
void ScrcpyServer::onAdbFinished(int exitCode, QByteArray,
                                 QByteArray errorOutput) {
  if (exitCode != 0) {
    step_ = Step::idle;
    emit failed(QString::fromUtf8(errorOutput));
    return;
  }
  if (step_ == Step::pushServer) {
    step_ = Step::enableReverse;
    runCurrentStep();
    return;
  }
  if (step_ == Step::enableReverse) {
    step_ = Step::executeServer;
    runCurrentStep();
    return;
  }
}
QString ScrcpyServer::socketName() const {
  return QStringLiteral("scrcpy_%1")
      .arg(options_.scid, 8, 16, QLatin1Char('0'));
}

QStringList ScrcpyServer::serverArguments() const {
  QStringList args;
  args << QStringLiteral("-s") << options_.serial;
  args << QStringLiteral("shell");
  args << QStringLiteral("CLASSPATH=%1").arg(options_.serverRemotePath);
  args << QStringLiteral("app_process");
  args << QStringLiteral("/");
  args << QStringLiteral("com.genymobile.scrcpy.Server");
  args << options_.serverVersion;
  args << QStringLiteral("scid=%1").arg(options_.scid, 8, 16, QLatin1Char('0'));
  args << QStringLiteral("log_level=info");
  args << QStringLiteral("video_bit_rate=%1").arg(options_.videoBitRate);
  args << QStringLiteral("audio=%1").arg(options_.audio ? "true" : "false");
  if (!options_.control) {
    args << QStringLiteral("control=false");
  }
  if (options_.maxSize > 0) {
    args << QStringLiteral("max_size=%1").arg(options_.maxSize);
  }
  if (options_.maxFps > 0) {
    args << QStringLiteral("max_fps=%1").arg(options_.maxFps);
  }
  if (options_.stayAwake) {
    args << QStringLiteral("stay_awake=true");
  }
  return args;
}
} // namespace playa::scrcpy