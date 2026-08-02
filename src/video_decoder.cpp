#include "video_decoder.hpp"
#include "android_input.hpp"
#include "video_stream_reader.hpp"
#include "yuv_frame.hpp"
#include <cerrno>
#include <cstdint>
#include <libavutil/pixfmt.h>
#include <qsize.h>
#include <qstringview.h>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/imgutils.h>
}
using namespace std;
using u8 = uint8_t;
using i64 = int64_t;
namespace playa::scrcpy {

VideoDecoder::VideoDecoder(QObject *parent) : QObject(parent) {}

VideoDecoder::~VideoDecoder() { close(); }

void VideoDecoder::onCodecReady(VideoCodec codec) { codec_ = codec; }

void VideoDecoder::onSessionReady(VideoSession session) {
  if (session.size != size_) {
    close();
    size_ = session.size;
  }
  ensureOpened();
}

bool VideoDecoder::open(VideoCodec codec, QSize size) {
  close();
  codec_ = codec;
  size_ = size;
  const int codecId = ffmpegCodecId(codec_);
  if (codecId == AV_CODEC_ID_NONE) {
    emit failed(QStringLiteral("unsupported video codec"));
    return false;
  }
  const AVCodec *decoder =
      avcodec_find_decoder(static_cast<AVCodecID>(codecId));
  if (!decoder) {
    emit failed(QStringLiteral("ffmpeg decoder not found"));
    return false;
  }
  codecContext_ = avcodec_alloc_context3(decoder);
  if (!codecContext_) {
    emit failed(QStringLiteral("could not allocate codec context"));
    return false;
  }
  codecContext_->flags |= AV_CODEC_FLAG_LOW_DELAY;
  codecContext_->width = size.width();
  codecContext_->height = size.height();
  codecContext_->pix_fmt = AV_PIX_FMT_YUV420P;
  const int ret = avcodec_open2(codecContext_, decoder, nullptr);
  if (ret < 0) {
    emit failed(
        QStringLiteral("could not open codec: %1").arg(ffmpegError(ret)));
    close();
    return false;
  }
  frame_ = av_frame_alloc();
  packet_ = av_packet_alloc();

  if (!frame_ || !packet_) {
    emit failed(QStringLiteral("could not allocate ffmpeg frame or packet"));
    close();
    return false;
  }

  return true;
}
bool VideoDecoder::ensureOpened() {
  if (codecContext_) {
    return true;
  }
  if (codec_ == VideoCodec::unknown || !size_.isValid()) {
    return false;
  }
  return open(codec_, size_);
}
void VideoDecoder::decode(VideoPacket packet) {
  if (!ensureOpened()) {
    return;
  }

  const bool mergeConfig =
      codec_ == VideoCodec::h264 || codec_ == VideoCodec::h265;

  if (packet.config && mergeConfig) {
    pendingConfig_ = std::move(packet.data);
    return;
  }

  QByteArray payload;
  if (mergeConfig && !pendingConfig_.isEmpty()) {
    payload.reserve(pendingConfig_.size() + packet.data.size());
    payload.append(pendingConfig_);
    payload.append(packet.data);
    pendingConfig_.clear();
  } else {
    payload = std::move(packet.data);
  }

  if (payload.isEmpty()) {
    return;
  }

  if (payload.size() > std::numeric_limits<int>::max()) {
    emit failed(QStringLiteral("video packet too large"));
    return;
  }

  av_packet_unref(packet_);

  const int allocRet = av_new_packet(packet_, static_cast<int>(payload.size()));
  if (allocRet < 0) {
    emit failed(QStringLiteral("could not allocate video packet: %1")
                    .arg(ffmpegError(allocRet)));
    return;
  }

  std::memcpy(packet_->data, payload.constData(),
              static_cast<size_t>(payload.size()));

  packet_->pts = static_cast<i64>(packet.pts);
  packet_->dts = packet_->pts;

  if (packet.keyFrame) {
    packet_->flags |= AV_PKT_FLAG_KEY;
  }

  const int sendRet = avcodec_send_packet(codecContext_, packet_);
  if (sendRet < 0) {
    emit failed(QStringLiteral("avcodec_send_packet failed: %1")
                    .arg(ffmpegError(sendRet)));
    return;
  }

  for (;;) {
    const int receiveRet = avcodec_receive_frame(codecContext_, frame_);

    if (receiveRet == AVERROR(EAGAIN) || receiveRet == AVERROR_EOF) {
      break;
    }

    if (receiveRet < 0) {
      emit failed(QStringLiteral("avcodec_receive_frame failed: %1")
                      .arg(ffmpegError(receiveRet)));
      break;
    }

    YuvFrame yuvFrame = makeYuvFrame(frame_);
    if (yuvFrame.isValid()) {
      emit frameReady(std::move(yuvFrame));
    }

    av_frame_unref(frame_);
  }
}
YuvFrame VideoDecoder::makeYuvFrame(const AVFrame *frame) const {
  if (!frame || frame->width <= 0 || frame->height <= 0) {
    return {};
  }
  const auto format = static_cast<AVPixelFormat>(frame->format);
  if (format != AV_PIX_FMT_YUV420P && format != AV_PIX_FMT_YUVJ420P) {
    return {};
  }
  YuvFrame result;
  result.size = QSize(frame->width, frame->height);
  result.strideY = frame->linesize[0];
  result.strideU = frame->linesize[1];
  result.strideV = frame->linesize[2];
  const int heightY = frame->height;
  const int heightU = frame->height / 2;
  const int heightV = frame->height / 2;
  result.y = QByteArray(reinterpret_cast<const char *>(frame->data[0]),
                        result.strideY * heightY);
  result.u = QByteArray(reinterpret_cast<const char *>(frame->data[1]),
                        result.strideU * heightU);
  result.v = QByteArray(reinterpret_cast<const char *>(frame->data[2]),
                        result.strideV * heightV);
  return result;
}
void VideoDecoder::close() {

  pendingConfig_.clear();
  if (packet_) {
    av_packet_free(&packet_);
  }
  if (frame_) {
    av_frame_free(&frame_);
  }
  if (codecContext_) {
    avcodec_free_context(&codecContext_);
  }
}
int VideoDecoder::ffmpegCodecId(VideoCodec codec) const {
  switch (codec) {
  case VideoCodec::h264:
    return AV_CODEC_ID_H264;
  case VideoCodec::h265:
    return AV_CODEC_ID_HEVC;
  case VideoCodec::av1:
    return AV_CODEC_ID_AV1;
  case VideoCodec::unknown:
    return AV_CODEC_ID_NONE;
  }

  return AV_CODEC_ID_NONE;
}

QString VideoDecoder::ffmpegError(int code) const {
  char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
  av_strerror(code, buffer, sizeof(buffer));
  return QString::fromUtf8(buffer);
}
} // namespace playa::scrcpy