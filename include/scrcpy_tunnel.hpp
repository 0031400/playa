#pragma once
#include <QSize>
#include <QString>
#include <QTcpServer>
#include <qobject.h>
#include <qtcpsocket.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace playa::scrcpy {
struct DeviceInfo {
  QString name;
};
class ScrcpyTunnel final : public QObject {
  Q_OBJECT
public:
  explicit ScrcpyTunnel(QObject *parent = nullptr);
  bool listen(quint16 port);
  void close();
  [[nodiscard]] quint16 port() const;
signals:
  void connected(DeviceInfo info, QTcpSocket *videoSocket,
                 QTcpSocket *controlSocket);
  void failed(QString message);

private:
  void onNewConnection();
  bool tryReadDeviceInfo(QTcpSocket *socket, DeviceInfo *info);
  QTcpServer server_;
  QTcpSocket *videoSocket_ = nullptr;
  QTcpSocket *controlSocket_ = nullptr;
  DeviceInfo deviceInfo_;
};

} // namespace playa::scrcpy