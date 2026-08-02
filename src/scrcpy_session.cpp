#include "scrcpy_session.hpp"
#include "scrcpy_server.hpp"
#include "scrcpy_tunnel.hpp"
#include "video_stream_reader.hpp"
#include <algorithm>
#include <qtcpsocket.h>
#include <qtmetamacros.h>

namespace playa::scrcpy {

ScrcpySession::ScrcpySession(QObject *parent) : QObject(parent) {
  connect(&tunnel_, &ScrcpyTunnel::connected, this,
          [this](DeviceInfo info, QTcpSocket *videoSocket,
                 QTcpSocket *controlSocket) {
            controlSocket_.attachSocket(controlSocket);
            videoReader_.attachSocket(videoSocket);
            emit connected(info);
          });
  connect(&tunnel_, &ScrcpyTunnel::failed, this, &ScrcpySession::failed);
  connect(&server_, &ScrcpyServer::failed, this, &ScrcpySession::failed);
  connect(&server_, &ScrcpyServer::stopped, this, &ScrcpySession::stopped);
  connect(&videoReader_, &VideoStreamReader::failed, this,
          &ScrcpySession::failed);
  connect(&videoReader_, &VideoStreamReader::disconnected, this,
          &ScrcpySession::stopped);
}

void ScrcpySession::start(ServerOptions options) {
  stop();
  if (!tunnel_.listen(options.localPort)) {
    return;
  }
  server_.start(std::move(options));
}
void ScrcpySession::stop() {
  controlSocket_.close();
  videoReader_.close();
  tunnel_.close();
  server_.stop();
}

ControlSocket *ScrcpySession::controlSocket() { return &controlSocket_; }

VideoStreamReader *ScrcpySession::videoReader() { return &videoReader_; }
} // namespace playa::scrcpy