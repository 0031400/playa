#pragma once

#include "video_stream_reader.hpp"

#include <QImage>
#include <QObject>
#include <QString>
#include <qobject.h>
#include <qtmetamacros.h>
#include "yuv_frame.hpp"
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

namespace playa::scrcpy {
class VideoDecoder final : public QObject {
  Q_OBJECT
public:
  explicit VideoDecoder(QObject *parent = nullptr);
  ~VideoDecoder() override;
  bool open(VideoCodec codec, QSize size);
  void close();
public slots:
  void onCodecReady(VideoCodec codec);
  void onSessionReady(VideoSession session);
  void decode(VideoPacket packet);
signals:
  void frameReady(YuvFrame frame);
  void failed(QString message);

private:
  bool ensureOpened();
  int ffmpegCodecId(VideoCodec codec) const;
  QString ffmpegError(int code) const;
  VideoCodec codec_ = VideoCodec::unknown;
  QByteArray pendingConfig_;
  QSize size_;
  AVCodecContext *codecContext_ = nullptr;
  YuvFrame makeYuvFrame(const AVFrame *frame) const;
  AVFrame *frame_ = nullptr;
  AVPacket *packet_ = nullptr;
};
} // namespace playa::scrcpy