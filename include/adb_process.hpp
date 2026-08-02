#pragma once
#include <qobject.h>
#include <qstringview.h>
#include <qtypes.h>
#include <QProcess>
namespace playa::adb {
class AdbProcess final : public QObject {
  Q_OBJECT
public:
  explicit AdbProcess(QObject *parent = nullptr);
  void setAdbPath(QString path);
  [[nodiscard]] bool isRunning() const;
  void execute(QStringList arguments);
  void kill();
  void devices();
  void push(QString serial, QString localPath, QString remotePath);
  void reverse(QString serial, QString socketName, quint16 localPort);
  void reverseRemove(QString serial, QString socketName);
  void forward(QString serial, quint16 localPort, QString socketName);
  void forwardRemove(QString serial, quint16 localPort);
signals:
  void started();
  void finished(int exitCode, QByteArray output, QByteArray errorOutput);
  void errorOccurred(QString message);

private:
  QString adbPath_ = QStringLiteral("adb");
  QProcess process_;
};

} // namespace playa::adb