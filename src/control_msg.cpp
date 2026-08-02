#include "control_msg.hpp"
#include "android_input.hpp"
#include <QByteArray>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <qstringview.h>
#include <qtypes.h>
#include <type_traits>
#include <variant>

using namespace std;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
namespace playa::scrcpy {
namespace {
class ByteWriter {
public:
  void u8(u8 value) { data_.append(static_cast<char>(value)); }
  void u16be(u16 value) {
    data_.append(static_cast<char>((value >> 8) & 0xff));
    data_.append(static_cast<char>(value & 0xff));
  }
  void u32be(u32 value) {
    data_.append(static_cast<char>((value >> 24) & 0xff));
    data_.append(static_cast<char>((value >> 16) & 0xff));
    data_.append(static_cast<char>((value >> 8) & 0xff));
    data_.append(static_cast<char>(value & 0xff));
  }
  void u64be(u64 value) {
    u32be(static_cast<u32>(value >> 32));
    u32be(static_cast<u32>(value & 0xffffffffu));
  }
  void bytes(const QByteArray &value) { data_.append(value); }
  QByteArray take() { return std::move(data_); }

private:
  QByteArray data_;
};
u16 floatToU16fp(float value) {
  value = clamp(value, 0.0f, 1.0f);
  return static_cast<u16>(lround(value * 0xffff));
}
u16 floatToI16fp(float value) {
  value = clamp(value, -1.0f, 1.0f);
  return static_cast<u16>(lround(value * 0x7fff));
}
void writePosition(ByteWriter &writer, const Position &position) {
  writer.u32be(static_cast<u32>(position.point.x()));
  writer.u32be(static_cast<u32>(position.point.y()));
  writer.u16be(static_cast<u16>(position.screenSize.width()));
  writer.u16be(static_cast<u16>(position.screenSize.height()));
}
void writeString(ByteWriter &writer, const QString &text, qsizetype maxLength) {
  QByteArray utf8 = text.toUtf8();
  if (utf8.size() > maxLength) {
    utf8.truncate(maxLength);
  }
  writer.u32be(static_cast<u32>(utf8.size()));
  writer.bytes(utf8);
}
}; // namespace
QByteArray serialize(const ControlMsg &msg) {
  ByteWriter writer;
  visit(
      [&](const auto &payload) {
        using T = decay_t<decltype(payload)>;
        if constexpr (is_same_v<T, InjectKeycode>) {
          writer.u8(static_cast<u8>(ControlMsgType::injectKeycode));
          writer.u8(static_cast<u8>(payload.action));
          writer.u32be(static_cast<u32>(payload.keycode));
          writer.u32be(payload.repeat);
          writer.u32be(static_cast<u32>(payload.metastate));
        } else if constexpr (std::is_same_v<T, InjectText>) {
          writer.u8(static_cast<u8>(ControlMsgType::injectText));
          writeString(writer, payload.text, 300);
        } else if constexpr (std::is_same_v<T, InjectTouch>) {
          writer.u8(static_cast<u8>(ControlMsgType::injectTouchEvent));
          writer.u8(static_cast<u8>(payload.action));
          writer.u64be(payload.pointerId);
          writePosition(writer, payload.position);
          writer.u16be(floatToU16fp(payload.pressure));
          writer.u32be(static_cast<u32>(payload.actionButton));
          writer.u32be(static_cast<u32>(payload.buttons));
        } else if constexpr (std::is_same_v<T, InjectScroll>) {
          writer.u8(static_cast<u8>(ControlMsgType::injectScrollEvent));
          writePosition(writer, payload.position);
          writer.u16be(static_cast<u16>(floatToI16fp(payload.horizontal)));
          writer.u16be(static_cast<u16>(floatToI16fp(payload.vertical)));
          writer.u32be(static_cast<u32>(payload.buttons));
        } else if constexpr (std::is_same_v<T, BackOrScreenOn>) {
          writer.u8(static_cast<u8>(ControlMsgType::backOrScreenOn));
          writer.u8(static_cast<u8>(payload.action));
        } else if constexpr (std::is_same_v<T, SetDisplayPower>) {
          writer.u8(static_cast<u8>(ControlMsgType::setDisplayPower));
          writer.u8(payload.on ? 1 : 0);
        } else if constexpr (std::is_same_v<T, RotateDevice>) {
          writer.u8(static_cast<u8>(ControlMsgType::rotateDevice));
        }
      },
      msg.payload);
  return writer.take();
};

ControlMsg keyDown(android::KeyCode keycode) {
  return ControlMsg{InjectKeycode{
      .action = android::KeyEventAction::down,
      .keycode = keycode,
  }};
}
ControlMsg keyUp(android::KeyCode keycode) {
  return ControlMsg{InjectKeycode{
      .action = android::KeyEventAction::up,
      .keycode = keycode,
  }};
}

ControlMsg touchDown(u64 pointerId, Position position) {
  return ControlMsg{InjectTouch{
      .action = android::MotionEventAction::down,
      .pointerId = pointerId,
      .position = position,
      .pressure = 1.0f,
  }};
}

ControlMsg touchMove(u64 pointerId, Position position) {
  return ControlMsg{InjectTouch{
      .action = android::MotionEventAction::move,
      .pointerId = pointerId,
      .position = position,
      .pressure = 1.0f,
  }};
}

ControlMsg touchUp(u64 pointerId, Position position) {
  return ControlMsg{InjectTouch{
      .action = android::MotionEventAction::up,
      .pointerId = pointerId,
      .position = position,
      .pressure = 0.0f,
  }};
}

ControlMsg scroll(Position position, float horizontal, float vertical) {
  return ControlMsg{InjectScroll{
      .position = position,
      .horizontal = horizontal,
      .vertical = vertical,
  }};
}
} // namespace playa::scrcpy