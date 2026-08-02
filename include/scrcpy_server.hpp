#pragma once
#include "adb_process.hpp"
#include <qobject.h>
#include <qstringview.h>
#include <qtmetamacros.h>
#include <qtypes.h>
namespace playa::scrcpy {
struct ServerOptions {
  QString serial;
  QString adbPath = QStringLiteral("adb");
  QString serverLocalPath;
  QString serverRemotePath =
      QStringLiteral("/data/local/tmp/scrcpy-server.jar");
  QString serverVersion = QStringLiteral("3.2");
  quint16 localPort = 27183;
  quint32 scid = 0x12345678;
  quint32 videoBitRate = 8000000;
  quint16 maxSize = 0;
  quint16 maxFps = 0;
  bool control = true;
  bool audio = false;
  bool stayAwake = false;
};
class ScrcpyServer final : public QObject {
  Q_OBJECT
public:
  explicit ScrcpyServer(QObject *parent = nullptr);
  void start(ServerOptions options);
  void stop();
signals:
  void started();
  void failed(QString message);
  void stopped();

private:
  enum class Step {
    idle,
    pushServer,
    enableReverse,
    executeServer,
    running,
  };
  void runCurrentStep();
  void onAdbFinished(int exitCode, QByteArray output, QByteArray errorOutput);
  QString socketName() const;
  QStringList serverArguments() const;
  ServerOptions options_;
  Step step_ = Step::idle;
  playa::adb::AdbProcess adb_;
  playa::adb::AdbProcess serverProcess_;
};
} // namespace playa::scrcpy