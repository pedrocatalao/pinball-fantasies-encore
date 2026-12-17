#pragma once
// A trial of Pinball Dreams' Ignition on the Fantasies engine, to judge how its layout plays
// with these physics before anything is built on it. Party Land is loaded as ever, and then
// its walls, picture, flippers and bumpers are replaced by Ignition's, read from the player's
// own copy of Pinball Dreams. No rules of Ignition's: nothing scores but the bumpers and the
// slingshots. Not a table anyone's score is kept on.
#include <array>
#include <filesystem>
#include <vector>

#include "core/Types.h"
#include "engine/dreams/PdRules.h"
#include "engine/game/Front.h"
#include "engine/view/TableScreen.h"

namespace encore {

class Engine;

class DreamsSpike {
 public:
  /// A one-way line of the map (surface 15), in this table's dots: from (x0, y0) to (x1, y1),
  /// shut to a ball's middle moving the way of (nx, ny), open to one moving against it.
  struct Gate {
    float x0, y0, x1, y1, nx, ny;
  };
  const std::vector<Gate>& gates() const { return gates_; }

  /// Reads PD.EXE, TABLE2M.IGN, TBLDETLO.IGN and PDTIT.VGA from `dir`. Throws DataError.
  static DreamsSpike load(const std::filesystem::path& dir);

  /// Ignition's music (LEVEL1.MOD), and what PD.EXE plays of it for each thing it asks for.
  struct Sounds {
    std::array<u8, 18> jingles{};  ///< a jingle's place in the module
    std::array<u8, 8> tunes{};     ///< a tune's
    std::array<u8, 19> effects{};  ///< an effect's sample
    u8 mainTune = 0;               ///< the place played between balls
  };
  const Sounds& sounds() const { return sounds_; }
  const Bytes& music() const { return music_; }

  /// The walls, flippers and zones, put into Party Land's memory before it starts.
  void lay(Engine& engine) const;
  /// The picture's colours, put in once it has started.
  void colour(Engine& engine) const;
  /// Ignition's banner for the menu: Pinball Dreams' own, from the screen its tables are chosen on.
  MenuBanner banner() const;
  /// The picture in Party Land's size, 320 by 576.
  const Bytes& picture() const { return picture_; }
  /// PD.EXE's data as loaded, for the rules; and the number of the map's line at each dot.
  const dreams::PdMemory& memory() const { return memory_; }
  const Bytes& events() const { return events_; }
  /// Ignition's ball, in its own colours.
  const BallSprite& ball() const { return ball_; }
  /// Ignition's own pictures of its flippers, left then right, each from at rest to raised.
  const std::vector<std::vector<TableScreen::Bat>>& bats() const { return bats_; }

 private:
  void layGates(Engine& engine) const;
  Bytes picture_;
  std::array<u8, 768> palette_{};  ///< 6 bits a part, as the video card takes them
  Bytes walls_, marks_, slopes_;   ///< masks of 40 bytes a row, 576 rows
  std::vector<Gate> gates_;
  dreams::PdMemory memory_;
  Sounds sounds_;
  Bytes music_;
  Bytes title_;                         ///< PDTIT.VGA: the four tables' banners, one under another
  std::array<u8, 768> titleColours_{};  ///< and their colours, 6 bits a part
  Bytes events_;
  std::vector<std::vector<TableScreen::Bat>> bats_;
  BallSprite ball_;
};

}  // namespace encore
