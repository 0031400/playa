#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QSize>

namespace playa::scrcpy {
struct YuvFrame {
  QSize size;
  QByteArray y;
  QByteArray u;
  QByteArray v;
  int strideY = 0;
  int strideU = 0;
  int strideV = 0;
  [[nodiscard]] bool isValid() const {
    return size.isValid() && !y.isEmpty() && !u.isEmpty() && !v.isEmpty() &&
           strideY > 0 && strideU > 0 && strideV > 0;
  }
};
} // namespace playa::scrcpy
Q_DECLARE_METATYPE(playa::scrcpy::YuvFrame)