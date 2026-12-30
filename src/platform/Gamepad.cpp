#include "platform/Gamepad.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

#include "core/Log.h"

namespace encore {

void Gamepads::close() {
  for (SDL_Gamepad* p : pads_) SDL_CloseGamepad(p);
  pads_.clear();
}

void Gamepads::asKey(SDL_Event& e, const std::function<u32(Pad)>& keyOf) {
  int button = -1;
  bool down = false;
  switch (e.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
      if (SDL_Gamepad* p = SDL_OpenGamepad(e.gdevice.which)) {
        pads_.push_back(p);
        const char* name = SDL_GetGamepadName(p);
        log::info(std::string("controller: ") + (name ? name : "no name"));
      }
      return;
    case SDL_EVENT_GAMEPAD_REMOVED:
      std::erase_if(pads_, [&](SDL_Gamepad* p) { return SDL_GetGamepadID(p) == e.gdevice.which ? (SDL_CloseGamepad(p), true) : false; });
      // what it held is let go
      for (u32& key : held_) {
        if (!key) continue;
        SDL_Event up{};
        up.key.type = SDL_EVENT_KEY_UP;
        up.key.key = std::exchange(key, 0);
        SDL_PushEvent(&up);
      }
      return;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
      // (SDL's buttons are in Pad's order as far as the directions)
      if (e.gbutton.button <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT) button = e.gbutton.button;
      down = e.gbutton.down;
      break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
      // pressed past one point and let go short of another, so that resting near it does not flutter
      const auto pressed = [&](std::size_t i, int value, int on, int off) {
        if (axis_[i] == (axis_[i] ? value > off : value >= on)) return false;
        axis_[i] = !axis_[i];
        return true;
      };
      const int v = e.gaxis.value;
      SDL_Gamepad* pad = SDL_GetGamepadFromID(e.gaxis.which);
      if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER && pressed(0, v, 12000, 8000)) button = static_cast<int>(Pad::LeftTrigger), down = axis_[0];
      if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER && pressed(1, v, 12000, 8000)) button = static_cast<int>(Pad::RightTrigger), down = axis_[1];
      if ((e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTX || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTY) && pad) {
        const int far = std::max(std::abs(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX)), std::abs(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY)));
        if (pressed(2, far, 24000, 12000)) button = static_cast<int>(Pad::Flick), down = axis_[2];
      }
      break;
    }
    default: return;
  }
  if (button < 0) {
    e = SDL_Event{};
    return;
  }
  u32& held = held_[static_cast<std::size_t>(button)];
  const u32 key = down ? (held ? 0 : keyOf(static_cast<Pad>(button))) : std::exchange(held, 0);
  if (down && key) held = key;
  e = SDL_Event{};
  if (!key) return;
  e.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  e.key.key = key;
  e.key.down = down;
}

void Gamepads::rumble(float low, float high, u32 ms) {
  const u64 now = SDL_GetTicks();
  if (now < until_ && std::max(low, high) < strength_) return;
  strength_ = std::max(low, high);
  until_ = now + ms;
  for (SDL_Gamepad* p : pads_) SDL_RumbleGamepad(p, static_cast<u16>(low * 0xffff), static_cast<u16>(high * 0xffff), ms);
}

}  // namespace encore
