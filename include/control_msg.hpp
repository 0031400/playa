#pragma once
#include "android_input.hpp"
#include <QPoint>
#include <QSize>
#include <cstdint>
#include <qstringview.h>
#include <variant>

using namespace std;
using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
namespace playa::scrcpy {
inline constexpr u64 pointer_id_mouse = UINT64_MAX;
inline constexpr u64 pointer_id_finger = UINT64_MAX - 1;
struct Position {
  QPoint point;
  QSize screenSize;
};
enum class ControlMsgType : u8 {
  injectKeycode = 0,
  injectText = 1,
  injectTouchEvent = 2,
  injectScrollEvent = 3,
  backOrScreenOn = 4,
  expandNotificationPanel = 5,
  expandSettingsPanel = 6,
  collapsePanels = 7,
  getClipboard = 8,
  setClipboard = 9,
  setDisplayPower = 10,
  rotateDevice = 11,
};
struct InjectKeycode {
  android::KeyEventAction action = android::KeyEventAction::down;
  android::KeyCode keycode = android::KeyCode::unknown;
  u32 repeat = 0;
  android::MetaState metastate = android::MetaState::none;
};
struct InjectText {
  QString text;
};
struct InjectTouch {
  android::MotionEventAction action = android::MotionEventAction::down;
  u64 pointerId = pointer_id_mouse;
  Position position;
  float pressure = 1.0f;
  android::MotionEventButton actionButton = android::MotionEventButton::none;
  android::MotionEventButton buttons = android::MotionEventButton::none;
};
struct InjectScroll {
  Position position;
  float horizontal = 0.0f;
  float vertical = 0.0f;
  android::MotionEventButton buttons = android::MotionEventButton::none;
};
struct BackOrScreenOn {
  android::KeyEventAction action = android::KeyEventAction::down;
};
struct SetDisplayPower {
  bool on = true;
};
struct RotateDevice {};
using ControlPayload =
    variant<InjectKeycode, InjectText, InjectTouch, InjectScroll,
            BackOrScreenOn, SetDisplayPower, RotateDevice>;
struct ControlMsg {
  ControlPayload payload;
};
QByteArray serialize(const ControlMsg &msg);
ControlMsg keyDown(android::KeyCode keycode);
ControlMsg keyUp(android::KeyCode keycode);
ControlMsg touchDown(u64 pointerId, Position position);
ControlMsg touchMove(u64 pointerId, Position position);
ControlMsg touchUp(u64 pointerId, Position position);
ControlMsg scroll(Position position,  float horizontal, float vertical);

} // namespace playa::scrcpy