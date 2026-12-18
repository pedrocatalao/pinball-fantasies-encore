#pragma once
// Options and high scores, stored in the DOS game's own formats (PINBALL.CFG, TABLEn.HI)
// so they stay interchangeable with the original.
#include <array>
#include <filesystem>

#include "core/Bcd.h"

namespace encore {

enum class ScrollSpeed : u8 { Hard, Medium, Soft };
inline i16 rawScrollSpeed(ScrollSpeed s) { return s == ScrollSpeed::Hard ? 20 : s == ScrollSpeed::Medium ? 11 : 9; }

/// Normal and High are the original's screens; Full and Tall are this version's, the whole table
/// at once: Full with High's pixels, Tall with square ones (for a screen turned on its side).
enum class Resolution : u8 { Normal, High, Full, Tall };

/// Table slope. Low and High are the original's. Higher is this remake's addition: the
/// same step again beyond High, with stronger flippers and plunger to match.
enum class Angle : u8 { Low, High, Higher };
inline Angle nextAngle(Angle a) { return a == Angle::High ? Angle::Higher : a == Angle::Higher ? Angle::Low : Angle::High; }

/// How hard a controller shakes.
enum class RumbleStrength : u8 { Off, Light, Strong };

struct Options {
  u8 balls = 5;  // the original's setup says 3; five is the game most people want
  Angle angle = Angle::High;
  ScrollSpeed scrollSpeed = ScrollSpeed::Medium;
  Resolution resolution = Resolution::Normal;
  bool noMusic = false;
  bool mono = false;
  // This version's own, kept beside PINBALL.CFG (sfx.txt, hd.txt, dotmatrix.txt) rather than in
  // it: the driver's own mixing rather than the remastered one, the 1994 pictures rather than
  // the HD, and where the dot display goes (core/Types.h).
  bool originalSound = false;
  bool originalPictures = false;
  DotMatrix dotMatrix = DotMatrix::Bottom;
  /// And portable: the game's things in the program's own folder (a portable.txt beside the
  /// program says so) rather than the system's folder for them, so that the game can go from
  /// machine to machine on a card with its scores. Changing it moves them (core/DataMove.h).
  bool portable = false;
  /// And the controller's layout (core/PadMap.h), kept in pad.txt: the flippers on the
  /// shoulders, or as the Atari Jaguar has them.
  bool classicPad = false;
  /// Whose button names the prompts use: 0 as detected, else a PadStyle (kept in buttons.txt).
  u8 buttonNames = 0;
  /// The controller's shaking (core/Rumble.h), kept in rumble.txt: how hard, and for what.
  RumbleStrength rumble = RumbleStrength::Light;
  bool rumbleBumpers = true, rumbleFlippers = true, rumbleLaunch = true, rumbleNudge = true;
};

/// Why PORTABLE cannot be changed in the options, if it cannot: the folder it would go to
/// cannot be written, has no room for the game's things, is one applications are installed
/// in (/Applications, Program Files), or on macOS is the hidden copy a quarantined
/// application is run from (the app has to be moved once with Finder first).
enum class PortableLock { None, ReadOnly, NoSpace, AppFolder, Translocated };

struct HighScore {
  Bcd score;
  std::array<u8, 3> name{};
};
using HighScores = std::array<HighScore, 4>;

struct Config {
  Options options;
  std::array<HighScores, 8> highScores;  ///< the four tables', then Ignition's, Steel Wheel's, Beat Box's and Nightmare's (engine/dreams)

  static Config defaults();
  /// Reads PINBALL.CFG and TABLEn.HI from `dir`, or failing that from `fallbackDir` (the
  /// game folder, so a player's DOS high scores carry over), keeping defaults otherwise.
  static Config load(const std::filesystem::path& dir, const std::filesystem::path& fallbackDir = {});
  static void saveOptions(const std::filesystem::path& dir, const Options& o);
  static void saveHighScores(const std::filesystem::path& dir, int table, const HighScores& s);
};

}  // namespace encore
