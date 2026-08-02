#pragma once
#include "control_socket.hpp"
#include "scrcpy_server.hpp"
#include "scrcpy_tunnel.hpp"
#include "video_stream_reader.hpp"
#include "video_decoder.hpp"
#include <QObject>
#include <QString>

namespace playa::scrcpy {
class ScrcpySession final : public QObject {
  Q_OBJECT

public:
  explicit ScrcpySession(QObject *parent = nullptr);
  void start(ServerOptions options);
  void stop();
  [[nodiscard]] ControlSocket *controlSocket();
  [[nodiscard]] VideoDecoder *videoDecoder();
  [[nodiscard]] VideoStreamReader *videoReader();
signals:
  void connected(DeviceInfo info);
  void failed(QString message);
  void stopped();

private:
  ScrcpyTunnel tunnel_;
  ScrcpyServer server_;
  ControlSocket controlSocket_;
  VideoDecoder videoDecoder_;
  VideoStreamReader videoReader_;
  bool running_ = false;
};
} // namespace playa::scrcpy