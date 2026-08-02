#include "control_socket.hpp"
#include "control_msg.hpp"
#include <qabstractsocket.h>
#include <qhashfunctions.h>
#include <qhostaddress.h>
#include <qobject.h>
#include <qtcpsocket.h>
#include <qtmetamacros.h>
namespace playa::scrcpy {
ControlSocket ::ControlSocket(QObject *parent) : QObject(parent) {}
void ControlSocket::connectToLocalPort(quint16 port) {
  close();
  socket_ = new QTcpSocket(this);
  ownsSocket = true;
  connect(socket_, &QTcpSocket::connected, this, &ControlSocket::connected);
  connect(socket_, &QTcpSocket::disconnected, this,
          &ControlSocket::disconnected);
  connect(socket_, &QTcpSocket::errorOccurred, this,
          [this](QAbstractSocket::SocketError) {
            emit errorOccurred(socket_ ? socket_->errorString()
                                       : QStringLiteral("socket error"));
          });
  socket_->connectToHost(QHostAddress::LocalHost, port);
}
void ControlSocket::attachSocket(QTcpSocket *socket) {
  close();
  socket_ = socket;
  ownsSocket = false;
  if (!socket_) {
    return;
  }
  socket_->setParent(this);
  connect(socket_, &QTcpSocket::connected, this, &ControlSocket::connected);
  connect(socket_, &QTcpSocket::disconnected, this,
          &ControlSocket::disconnected);
  connect(socket_, &QTcpSocket::errorOccurred, this,
          [this](QAbstractSocket::SocketError) {
            emit errorOccurred(socket_ ? socket_->errorString()
                                       : QStringLiteral("socket error"));
          });
}

void ControlSocket::close() {
  if (!socket_) {
    return;
  }
  socket_->disconnect(this);
  socket_->close();
  if (ownsSocket) {
    socket_->deleteLater();
  }
  socket_ = nullptr;
  ownsSocket = false;
}

bool ControlSocket::isConnected() const {
  return socket_ && socket_->state() == QAbstractSocket::ConnectedState;
}

bool ControlSocket::send(const ControlMsg &msg) {
  return sendRaw(serialize(msg));
}
bool ControlSocket::sendRaw(const QByteArray &data) {
  if (!isConnected() || data.isEmpty()) {
    return false;
  }
  const auto written = socket_->write(data);
  return written == data.size();
}
} // namespace playa::scrcpy