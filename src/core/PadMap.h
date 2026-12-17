#pragma once
// What a game controller's buttons mean, screen by screen, as the keys the game already knows.
// The table is given only Keys, so a game played with a controller records, replays and is
// verified exactly as one played on the keyboard. Nothing here knows of the windowing library.
#include <array>
#include <string_view>
#include <utility>
#include <vector>

#include "core/Keys.h"

namespace encore {

/// By where they are, not by what is printed on them: A is the lowest of the four.
enum class PadButton : u8 {
  A, B, X, Y, Back, Start, L1, R1, L2, R2, L3, R3, Up, Down, Left, Right,
  Nudge,  ///< the right stick, flicked
};
constexpr std::size_t kPadButtons = 17;

/// What prompts on screen name: the keyboard's keys, or a kind of controller's buttons.
enum class PadStyle : u8 { Keys, Xbox, PlayStation, Nintendo };

/// What is printed on a controller, by where the button is. Those of the lower and the right
/// button are a letter each, to fit where the game says Y or N.
struct PadNames {
  std::string_view south, east, west, north, start, back;
};
const PadNames& padNames(PadStyle style);
/// The names to show: the player's choice over what was detected (0 is no choice, else a
/// PadStyle), since no list of controllers is complete and some pass themselves off as others.
PadStyle chosenStyle(PadStyle detected, u8 choice);

/// Which screen the buttons are being pressed on.
enum class PadContext : u8 {
  Menu,      ///< the four tables' banners, with a cursor over them
  MenuPage,  ///< the slides, and the pages shown in place of the banners
  Options,
  Table,     ///< a table, played or waiting for a game
  Paused,
  Question,  ///< yes or no
  Name,      ///< initials for a best score
};

/// Shoulders: flippers on the shoulders and triggers. Classic: as the Atari Jaguar's first
/// setup has it, the left flipper on the directions and the right on a face button.
enum class PadLayout : u8 { Shoulders, Classic };

/// What is for this version itself and not a key of the game's.
enum class PadCommand : u8 {
  ToggleCrt, ToggleArt,
  CursorPrevious, CursorNext, Launch,
  QuitHeld, QuitReleased,  ///< Back in the menu, which quits only when held
  Letter,                  ///< letter() has changed
};

struct PadOutput {
  enum class Kind : u8 { KeyDown, KeyUp, Command } kind;
  Key key = Key::None;
  PadCommand command = PadCommand::ToggleCrt;
  bool operator==(const PadOutput&) const = default;
};

class PadMap {
 public:
  using Outputs = std::vector<PadOutput>;

  PadLayout layout = PadLayout::Shoulders;
  /// A game is under way at the table: Start pauses it and Y adds a player. With none, Start
  /// starts one.
  bool playing = false;

  /// The screen now shown. Whatever is held is let go when it changes.
  Outputs setContext(PadContext context);
  PadContext context() const { return context_; }
  Outputs press(PadButton button);
  Outputs release(PadButton button);
  Outputs releaseAll();
  /// The letter offered for the next initial: 'A' to 'Z', or a space.
  u8 letter() const { return letter_; }

 private:
  Key keyOf(PadButton button) const;
  void hold(PadButton button, Key key, Outputs& out);
  void step(int by, Outputs& out);

  PadContext context_ = PadContext::MenuPage;
  u8 letter_ = 'A';
  std::array<Key, kPadButtons> held_{};        ///< the key each button is holding down
  std::array<bool, kPadButtons> quitting_{};   ///< the button is being held to quit
  std::array<u8, 64> count_{};                 ///< how many buttons hold each key
};

/// A trigger or a stick's direction, which is pressed past one point and let go short of
/// another, so that resting near either does not flutter.
class PadAxis {
 public:
  PadAxis(int press, int release) : press_(press), release_(release) {}
  /// True when `value` changed whether it is pressed.
  bool set(int value) {
    const bool now = down_ ? value > release_ : value >= press_;
    return std::exchange(down_, now) != now;
  }
  bool down() const { return down_; }

 private:
  int press_, release_;
  bool down_ = false;
};

}  // namespace encore
