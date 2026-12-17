#pragma once
// The controllers plugged in, as presses and releases of PadButton: any of them plays.
#include <utility>
#include <vector>

#include "core/PadMap.h"

struct SDL_Gamepad;
union SDL_Event;

namespace encore {

class Gamepads {
 public:
  Gamepads() = default;
  Gamepads(const Gamepads&) = delete;
  Gamepads& operator=(const Gamepads&) = delete;
  ~Gamepads();

  struct Press {
    PadButton button;
    bool down;
  };
  /// What the event did to the buttons; nothing for an event that is not a controller's.
  std::vector<Press> handle(const SDL_Event& e);
  /// Runs the motors of the controller last used; one without motors takes no notice.
  void rumble(u16 low, u16 high, u32 ms);
  bool none() const { return pads_.empty(); }
  /// Whose names are on the controller in use (the first plugged in, before one is).
  PadStyle style() const;
  /// The last event handled was the controller in use going away.
  bool lostInUse() const { return lost_; }
  /// Closes every controller; before SDL is shut down.
  void close();

 private:
  struct Pad {
    u32 id;
    SDL_Gamepad* handle;
    PadAxis leftTrigger{12000, 8000}, rightTrigger{12000, 8000};
    PadAxis left{20000, 14000}, right{20000, 14000}, up{20000, 14000}, down{20000, 14000};
    PadAxis flickX{24000, 12000}, flickY{24000, 12000};
  };
  std::vector<Pad> pads_;
  u32 used_ = 0;  ///< the controller last pressed
  bool lost_ = false;
};

}  // namespace encore
