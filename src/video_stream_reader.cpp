#include "video_stream_reader.hpp"
#include <qsize.h>
#include <qstringview.h>
#include <qtcpsocket.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace playa::scrcpy {
namespace {
constexpr quint64 packetFlagSession = 1ULL << 63;
constexpr quint64 packetFlagConfig = 1ULL << 62;
constexpr quint64 packetFlagKeyFrame = 1ULL << 61;
constexpr quint64 ptsMask = packetFlagKeyFrame - 1;
}; // namespace

VideoStreamReader::VideoStreamReader(QObject *parent) : QObject(parent) {}

void VideoStreamReader::attachSocket(QTcpSocket *socket) {
  close();
  socket_ = socket;
  if (!socket_) {
    return;
  }
  socket_->setParent(this);
  state_ = State::codec;
  connect(socket_, &QTcpSocket::readyRead, this,
          &VideoStreamReader::onReadyRead);
  connect(socket_, &QTcpSocket::disconnected, this,
          &VideoStreamReader::disconnected);
  onReadyRead();
}

void VideoStreamReader::close() {
  if (!socket_) {
    return;
  }
  socket_->disconnect(this);
  socket_->close();
  socket_->deleteLater();
  socket_ = nullptr;
  state_ = State::codec;
}

void VideoStreamReader::onReadyRead() {
  while (socket_) {
    if (state_ == State::codec && !consumeCodec()) {
      return;
    }
    if (state_ == State::header && !consumeHeader()) {
      return;
    }
    if (state_ == State::payload && !consumePayload()) {
      return;
    }
  }
}
bool VideoStreamReader::consumeCodec() {
  if (socket_->bytesAvailable() < 4) {
    return false;
  }
  const QByteArray data = socket_->read(4);
  const quint32 codecId = read32be(data.constData());
  VideoCodec codec = VideoCodec::unknown;
  if (codecId == 0x68323634) {
    codec = VideoCodec::h264;
  } else if (codecId == 0x68323635) {
    codec = VideoCodec::h265;
  } else if (codecId == 0x00617631) {
    codec = VideoCodec::av1;
  }
  emit codecReady(codec);
  state_ = State::header;
  return true;
}

bool VideoStreamReader::consumeHeader() {
  if (!socket_ || socket_->bytesAvailable() < 12) {
    return false;
  }

  const QByteArray header = socket_->read(12);
  const quint64 ptsFlags = read64be(header.constBegin());
  if (ptsFlags & packetFlagSession) {
    VideoSession session;
    session.clientResized = header[3] & 1;
    session.size = QSize(int(read32be(header.constData() + 4)),
                         int(read32be(header.constData() + 8)));
    emit sessionReady(session);
    state_ = State::header;
    return true;
  }
  currentLength_ = read32be(header.constBegin() + 8);
  currentConfig_ = ptsFlags & packetFlagConfig;
  currentKeyFrame_ = ptsFlags & packetFlagKeyFrame;
  currentPts_ = ptsFlags & ptsMask;
  state_ = State::payload;
  return true;
}

bool VideoStreamReader::consumePayload() {
  if (socket_->bytesAvailable() < currentLength_) {
    return false;
  }
  VideoPacket packet;
  packet.pts = currentPts_;
  packet.config = currentConfig_;
  packet.keyFrame = currentKeyFrame_;
  packet.data = socket_->read(currentLength_);
  emit packetReady(packet);
  state_ = State::header;
  return true;
}
quint32 VideoStreamReader::read32be(const char *data) const {
  return (quint32(quint8(data[0])) << 24) | (quint32(quint8(data[1])) << 16) |
         (quint32(quint8(data[2])) << 8) | quint32(quint8(data[3]));
}
quint64 VideoStreamReader::read64be(const char *data) const {
  return (quint64(read32be(data)) << 32) | read32be(data + 4);
}

} // namespace playa::scrcpy