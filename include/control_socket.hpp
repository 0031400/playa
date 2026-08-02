#pragma once
#include "control_msg.hpp"
#include <QTcpSocket>
#include <qobject.h>
#include <qstringview.h>
#include <qtcpsocket.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace playa::scrcpy {
class ControlSocket final : public QObject {
  Q_OBJECT
public:
  explicit ControlSocket(QObject *parent = nullptr);
  void connectToLocalPort(quint16 port);
  void attachSocket(QTcpSocket *socket);
  void close();
  [[nodiscard]] bool isConnected() const;
  bool send(const ControlMsg &msg);
  bool sendRaw(const QByteArray &data);
signals:
  void connected();
  void disconnected();
  void errorOccurred(QString message);

private:
  QTcpSocket *socket_ = nullptr;
  bool ownsSocket = false;
};
} // namespace playa::scrcpy