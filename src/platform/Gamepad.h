#pragma once
// Game controllers, read as the keyboard: each press is made the key it stands for on the
// screen shown, so that the game, its recordings among it, only ever knows keys.
#include <array>
#include <functional>
#include <vector>

#include "core/Types.h"

union SDL_Event;
struct SDL_Gamepad;

namespace encore {

/// By where it is, not by what is printed on it: South is the lowest of the four.
enum class Pad : u8 {
  South, East, West, North, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
  Up, Down, Left, Right, LeftTrigger, RightTrigger, Flick,  ///< (the right stick pushed hard)
};

class Gamepads {
 public:
  ~Gamepads() { close(); }
  /// The event, a controller's press, made a key press of `keyOf(button)` (an SDL_Keycode; 0
  /// for none), its release the release of the same key. Any other of a controller's, emptied.
  void asKey(SDL_Event& e, const std::function<u32(Pad)>& keyOf);
  /// The motors, for `ms`; a pulse at least as strong as this still running is left as it is.
  void rumble(float low, float high, u32 ms);
  void close();

 private:
  std::vector<SDL_Gamepad*> pads_;
  std::array<u32, 18> held_{};  ///< the key each button holds down
  std::array<bool, 3> axis_{};  ///< the triggers and the flick, pressed
  float strength_ = 0;          ///< the pulse running
  u64 until_ = 0;
};

}  // namespace encore
