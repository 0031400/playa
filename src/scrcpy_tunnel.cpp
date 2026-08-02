#include "scrcpy_tunnel.hpp"
#include <qcontainerfwd.h>
#include <qhashfunctions.h>
#include <qhostaddress.h>
#include <qsize.h>
#include <qstringview.h>
#include <qtcpserver.h>
#include <qtcpsocket.h>
#include <qtmetamacros.h>
#include <qtypes.h>
namespace playa::scrcpy {
namespace {
constexpr int deviceNameLength = 64;

}; // namespace

ScrcpyTunnel::ScrcpyTunnel(QObject *parent) : QObject(parent) {
  server_.setMaxPendingConnections(2);
  connect(&server_, &QTcpServer::newConnection, this,
          &ScrcpyTunnel::onNewConnection);
}
bool ScrcpyTunnel::listen(quint16 port) {
  close();
  if (!server_.listen(QHostAddress::LocalHost, port)) {
    emit failed(server_.errorString());
    return false;
  }
  return true;
}
void ScrcpyTunnel::close() {
  server_.close();
  if (videoSocket_) {
    videoSocket_->deleteLater();
    videoSocket_ = nullptr;
  }
  if (controlSocket_) {
    controlSocket_->deleteLater();
    controlSocket_ = nullptr;
  }
}

quint16 ScrcpyTunnel::port() const { return server_.serverPort(); }

void ScrcpyTunnel::onNewConnection() {
  while (server_.hasPendingConnections()) {
    QTcpSocket *socket = server_.nextPendingConnection();
    socket->setParent(this);
    if (!videoSocket_) {
      videoSocket_ = socket;
      if (!tryReadDeviceInfo(videoSocket_, &deviceInfo_)) {
        close();
        emit failed(QStringLiteral("could not read scrcpy device info"));
        return;
      }
      return;
    }
    if (!controlSocket_) {
      controlSocket_ = socket;
      server_.close();
      emit connected(deviceInfo_, videoSocket_, controlSocket_);
      videoSocket_ = nullptr;
      controlSocket_ = nullptr;
      return;
    }
    socket->deleteLater();
  }
}
bool ScrcpyTunnel::tryReadDeviceInfo(QTcpSocket *socket, DeviceInfo *info) {
  if (!socket || !info) {
    return false;
  }
  if (socket->bytesAvailable() < deviceNameLength) {
    if (!socket->waitForReadyRead(3000)) {
      return false;
    }
  }
  if (socket->bytesAvailable() < deviceNameLength) {
    return false;
  }
  QByteArray nameBytes = socket->read(deviceNameLength);
  if (nameBytes.size() != deviceNameLength) {
    return false;
  }
  const int zeroIndex = nameBytes.indexOf('\0');
  if (zeroIndex >= 0) {
    nameBytes.truncate(zeroIndex);
  }
  info->name = QString::fromUtf8(nameBytes);
  return !info->name.isEmpty();
}
} // namespace playa::scrcpy