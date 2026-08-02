#pragma once
#include <QSize>
#include <qobject.h>
#include <qstringview.h>
#include <qtcpsocket.h>
#include <qtmetamacros.h>
#include <qtypes.h>
namespace playa::scrcpy {
enum class VideoCodec {
  unknown,
  h264,
  h265,
  av1,
};
struct VideoSession {
  QSize size;
  bool clientResized = false;
};
struct VideoPacket {
  QByteArray data;
  quint64 pts = 0;
  bool config = false;
  bool keyFrame = false;
};
class VideoStreamReader final : public QObject {
  Q_OBJECT
public:
  explicit VideoStreamReader(QObject *parent = nullptr);
  void attachSocket(QTcpSocket *socket);
  void close();
signals:
  void codecReady(VideoCodec codec);
  void sessionReady(VideoSession session);
  void packetReady(VideoPacket packet);
  void failed(QString message);
  void disconnected();

private:
  enum class State {
    codec,
    header,
    payload,
  };
  void onReadyRead();
  bool consumeCodec();
  bool consumeHeader();
  bool consumePayload();
  quint32 read32be(const char *data) const;
  quint64 read64be(const char *data) const;
  QTcpSocket *socket_ = nullptr;
  State state_ = State::codec;
  quint64 currentPts_ = 0;
  quint32 currentLength_ = 0;
  bool currentConfig_ = false;
  bool currentKeyFrame_ = false;
};
} // namespace playa::scrcpy