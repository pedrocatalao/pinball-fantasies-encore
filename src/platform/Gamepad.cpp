#include "platform/Gamepad.h"
#include <optional>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>

#include "core/Log.h"

namespace encore {

namespace {
std::optional<PadButton> buttonOf(int b) {
  switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return PadButton::A;
    case SDL_GAMEPAD_BUTTON_EAST: return PadButton::B;
    case SDL_GAMEPAD_BUTTON_WEST: return PadButton::X;
    case SDL_GAMEPAD_BUTTON_NORTH: return PadButton::Y;
    case SDL_GAMEPAD_BUTTON_BACK: return PadButton::Back;
    case SDL_GAMEPAD_BUTTON_START: return PadButton::Start;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return PadButton::L1;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return PadButton::R1;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return PadButton::L3;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return PadButton::R3;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return PadButton::Up;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return PadButton::Down;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return PadButton::Left;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return PadButton::Right;
    default: return std::nullopt;
  }
}
}  // namespace

Gamepads::~Gamepads() { close(); }

void Gamepads::close() {
  for (Pad& p : pads_) SDL_CloseGamepad(p.handle);
  pads_.clear();
}

std::vector<Gamepads::Press> Gamepads::handle(const SDL_Event& e) {
  std::vector<Press> out;
  lost_ = false;
  auto find = [&](u32 id) { return std::find_if(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.id == id; }); };
  switch (e.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
      if (find(e.gdevice.which) == pads_.end()) {
        if (SDL_Gamepad* handle = SDL_OpenGamepad(e.gdevice.which)) {
          pads_.push_back(Pad{e.gdevice.which, handle});
          const char* name = SDL_GetGamepadName(handle);
          log::info(std::string("controller: ") + (name ? name : "unnamed"));
        } else {
          log::error(std::string("controller not opened: ") + SDL_GetError());
        }
      }
      break;
    case SDL_EVENT_GAMEPAD_REMOVED:
      if (const auto p = find(e.gdevice.which); p != pads_.end()) {
        lost_ = p->id == used_;
        SDL_CloseGamepad(p->handle);
        pads_.erase(p);
        // (whatever it was holding is let go; another still held is pressed again by its owner)
        for (std::size_t i = 0; i < kPadButtons; ++i) out.push_back({static_cast<PadButton>(i), false});
      }
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
      if (e.gbutton.down) used_ = e.gbutton.which;
      if (const auto b = buttonOf(e.gbutton.button)) out.push_back({*b, e.gbutton.down});
      break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
      const auto p = find(e.gaxis.which);
      if (p == pads_.end()) break;
      const int v = e.gaxis.value;
      auto feed = [&](PadAxis& axis, int value, PadButton button) {
        if (!axis.set(value)) return;
        if (axis.down()) used_ = e.gaxis.which;
        out.push_back({button, axis.down()});
      };
      switch (e.gaxis.axis) {
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: feed(p->leftTrigger, v, PadButton::L2); break;
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: feed(p->rightTrigger, v, PadButton::R2); break;
        case SDL_GAMEPAD_AXIS_LEFTX: feed(p->left, -v, PadButton::Left); feed(p->right, v, PadButton::Right); break;
        case SDL_GAMEPAD_AXIS_LEFTY: feed(p->up, -v, PadButton::Up); feed(p->down, v, PadButton::Down); break;
        case SDL_GAMEPAD_AXIS_RIGHTX: feed(p->flickX, std::abs(v), PadButton::Nudge); break;
        case SDL_GAMEPAD_AXIS_RIGHTY: feed(p->flickY, std::abs(v), PadButton::Nudge); break;
        default: break;
      }
      break;
    }
    default: break;
  }
  return out;
}

PadStyle Gamepads::style() const {
  const auto used = std::find_if(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.id == used_; });
  if (pads_.empty()) return PadStyle::Xbox;
  // (by what is printed on the lowest of the four)
  switch (SDL_GetGamepadButtonLabel((used == pads_.end() ? pads_.front() : *used).handle, SDL_GAMEPAD_BUTTON_SOUTH)) {
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return PadStyle::PlayStation;
    case SDL_GAMEPAD_BUTTON_LABEL_B: return PadStyle::Nintendo;
    default: return PadStyle::Xbox;
  }
}

void Gamepads::rumble(u16 low, u16 high, u32 ms) {
  for (const Pad& p : pads_)
    if (p.id == used_) SDL_RumbleGamepad(p.handle, low, high, ms);
}

}  // namespace encore
