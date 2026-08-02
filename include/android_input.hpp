#pragma once
#include <cstdint>
using namespace std;
using u8 = uint8_t;
using u32 = uint32_t;
namespace playa::android {
enum class KeyEventAction : u8 {
  down = 0,
  up = 1,
};
enum class MotionEventAction : u8 {
  down = 0,
  up = 1,
  move = 2,
};
enum class MotionEventButton : u32 {
  none = 0,
  primary = 1u << 0,
  secondary = 1u << 1,
  tertiary = 1u << 2,
};
enum class MetaState : u32 {
  none = 0,
};
enum class KeyCode : u32 {
  unknown = 0,
  home = 3,
  back = 4,
  dpad_up = 19,
  dpad_down = 20,
  dpad_left = 21,
  dpad_right = 22,
  volume_up = 24,
  volume_down = 25,
  power = 26,
  tab = 61,
  space = 62,
  enter = 66,
  escape = 111,
  app_switch = 187,
};
}; // namespace playa::android