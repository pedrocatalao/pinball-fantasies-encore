#include "core/PadMap.h"

namespace encore {

namespace {
PadOutput command(PadCommand c) { return {PadOutput::Kind::Command, Key::None, c}; }
std::size_t at(PadButton b) { return static_cast<std::size_t>(b); }
}  // namespace

const PadNames& padNames(PadStyle style) {
  static constexpr PadNames kXbox{"A", "B", "X", "Y", "START", "SELECT"};
  static constexpr PadNames kPlayStation{"X", "O", "SQUARE", "TRIANGLE", "OPTIONS", "SHARE"};
  static constexpr PadNames kNintendo{"B", "A", "Y", "X", "PLUS", "MINUS"};
  return style == PadStyle::PlayStation ? kPlayStation : style == PadStyle::Nintendo ? kNintendo : kXbox;
}

PadStyle chosenStyle(PadStyle detected, u8 choice) {
  if (detected == PadStyle::Keys || !choice || choice > static_cast<u8>(PadStyle::Nintendo)) return detected;
  return static_cast<PadStyle>(choice);
}

/// The key a button holds down on this screen, or none.
Key PadMap::keyOf(PadButton b) const {
  using B = PadButton;
  switch (context_) {
    case PadContext::Table:
      switch (b) {
        case B::L1: case B::L2: return Key::ShiftLeft;
        case B::R1: case B::R2: return Key::ShiftRight;
        case B::Start: return playing ? Key::P : Key::Enter;
        case B::Y: return playing ? Key::Enter : Key::None;
        case B::Back: return Key::Escape;
        case B::Nudge: return Key::Space;
        default: break;
      }
      if (layout == PadLayout::Classic) {
        switch (b) {
          case B::Up: case B::Down: case B::Left: case B::Right: return Key::ShiftLeft;
          case B::A: return Key::ShiftRight;
          case B::B: return Key::Space;
          case B::X: return Key::ArrowDown;
          default: return Key::None;
        }
      }
      switch (b) {
        case B::A: case B::Down: return Key::ArrowDown;
        case B::B: return Key::Space;
        case B::Up: return Key::ArrowUp;
        default: return Key::None;
      }
    case PadContext::Paused:
      switch (b) {
        case B::X: return Key::A;  // angle
        case B::B: return Key::S;  // scrolling
        case B::A: return Key::R;  // resolution
        case B::L3: return Key::M;  // music
        case B::Up: return Key::ArrowUp;
        case B::Down: return Key::ArrowDown;
        case B::Y: case B::Start: return Key::P;
        case B::Back: return Key::Escape;
        default: return Key::None;
      }
    case PadContext::Question:
      switch (b) {
        case B::A: return Key::Y;
        case B::B: case B::Back: return Key::N;
        default: return Key::None;
      }
    case PadContext::Options:
      switch (b) {
        case B::Up: return Key::ArrowUp;
        case B::Down: return Key::ArrowDown;
        case B::A: return Key::Enter;
        case B::B: case B::Back: case B::Start: return Key::Escape;
        default: return Key::None;
      }
    case PadContext::MenuPage:
      switch (b) {
        case B::A: case B::B: return Key::Space;
        case B::Start: case B::X: return Key::F5;
        default: return Key::None;
      }
    case PadContext::Menu:
      switch (b) {
        case B::Start: case B::X: return Key::F5;
        default: return Key::None;
      }
    case PadContext::Name:
      return b == B::Start ? Key::Enter : Key::None;
  }
  return Key::None;
}

void PadMap::hold(PadButton button, Key key, Outputs& out) {
  held_[at(button)] = key;
  if (count_[static_cast<std::size_t>(key)]++ == 0) out.push_back({PadOutput::Kind::KeyDown, key});
}

void PadMap::step(int by, Outputs& out) {
  constexpr int kLetters = 27;  // A to Z, and a space
  const int now = letter_ == ' ' ? 26 : letter_ - 'A';
  const int next = (now + by + kLetters) % kLetters;
  letter_ = next == 26 ? u8{' '} : static_cast<u8>('A' + next);
  out.push_back(command(PadCommand::Letter));
}

PadMap::Outputs PadMap::press(PadButton b) {
  using B = PadButton;
  Outputs out;
  if (held_[at(b)] != Key::None || quitting_[at(b)]) return out;
  if (context_ != PadContext::Paused) {
    if (b == B::L3 && context_ != PadContext::Name) return {command(PadCommand::ToggleCrt)};
  }
  if (b == B::R3) return {command(PadCommand::ToggleArt)};
  // held, Back quits from anywhere in the menu, its slides and pages among it
  if (b == B::Back && (context_ == PadContext::Menu || context_ == PadContext::MenuPage)) {
    quitting_[at(b)] = true;
    return {command(PadCommand::QuitHeld)};
  }
  if (context_ == PadContext::Menu) {
    if (b == B::Left || b == B::Up) return {command(PadCommand::CursorPrevious)};
    if (b == B::Right || b == B::Down) return {command(PadCommand::CursorNext)};
    if (b == B::A) return {command(PadCommand::Launch)};
  }
  if (context_ == PadContext::Name) {
    if (b == B::Up || b == B::Right) step(1, out);
    if (b == B::Down || b == B::Left) step(-1, out);
    if (b == B::A) hold(b, letter_ == ' ' ? Key::Space : static_cast<Key>(static_cast<int>(Key::A) + (letter_ - 'A')), out);
    if (!out.empty() || b == B::A) return out;
  }
  if (const Key key = keyOf(b); key != Key::None) hold(b, key, out);
  return out;
}

PadMap::Outputs PadMap::release(PadButton b) {
  Outputs out;
  if (std::exchange(quitting_[at(b)], false)) out.push_back(command(PadCommand::QuitReleased));
  const Key key = std::exchange(held_[at(b)], Key::None);
  if (key != Key::None && --count_[static_cast<std::size_t>(key)] == 0) out.push_back({PadOutput::Kind::KeyUp, key});
  return out;
}

PadMap::Outputs PadMap::releaseAll() {
  Outputs out;
  for (std::size_t i = 0; i < kPadButtons; ++i)
    for (const PadOutput& o : release(static_cast<PadButton>(i))) out.push_back(o);
  return out;
}

PadMap::Outputs PadMap::setContext(PadContext context) {
  if (context == context_) return {};
  const auto menu = [](PadContext c) { return c == PadContext::Menu || c == PadContext::MenuPage; };
  const auto held = menu(context_) && menu(context) ? quitting_ : decltype(quitting_){};
  if (menu(context_) && menu(context)) quitting_ = {};
  Outputs out = releaseAll();
  if (menu(context_) && menu(context)) quitting_ = held;
  if (context == PadContext::Name) letter_ = 'A';
  context_ = context;
  return out;
}

}  // namespace encore
