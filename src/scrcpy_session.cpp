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
            running_ = true;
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
  connect(&videoReader_, &VideoStreamReader::codecReady, &videoDecoder_,
          &VideoDecoder::onCodecReady);

  connect(&videoReader_, &VideoStreamReader::sessionReady, &videoDecoder_,
          &VideoDecoder::onSessionReady);

  connect(&videoReader_, &VideoStreamReader::packetReady, &videoDecoder_,
          &VideoDecoder::decode);

  connect(&videoDecoder_, &VideoDecoder::failed, this, &ScrcpySession::failed);
}

void ScrcpySession::start(ServerOptions options) {
  if (running_) {
    stop();
  }
  if (!tunnel_.listen(options.localPort)) {
    return;
  }
  server_.start(std::move(options));
}
void ScrcpySession::stop() {
  const bool wasRunning = running_;
  running_ = false;
  controlSocket_.close();
  videoReader_.close();
  tunnel_.close();
  server_.stop();
  if (wasRunning) {
    emit stopped();
  }
}

ControlSocket *ScrcpySession::controlSocket() { return &controlSocket_; }
VideoDecoder *ScrcpySession::videoDecoder() { return &videoDecoder_; }
VideoStreamReader *ScrcpySession::videoReader() { return &videoReader_; }
} // namespace playa::scrcpy