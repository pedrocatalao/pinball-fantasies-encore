#pragma once
// What a Pinball Dreams table brings to the Fantasies engine, read from the player's own copy
// of Pinball Dreams: its picture, flippers, ball, sounds and maps. Party Land is loaded as ever
// (DreamsTable), and these put in the place of its own.
#include <array>
#include <filesystem>
#include <vector>

#include "core/Types.h"
#include "engine/dreams/PdPhysics.h"
#include "engine/dreams/PdRules.h"
#include "engine/game/Front.h"
#include "engine/view/TableScreen.h"

namespace encore {

class Engine;

class DreamsData {
 public:
  /// Reads PD.EXE, the table's picture and maps, and PDTIT.VGA from `dir`. The table is PD.EXE's
  /// number for it: 0 Ignition, 1 Steel Wheel. Throws DataError.
  static DreamsData load(const std::filesystem::path& dir, int table = 0);
  int table() const { return table_; }

  /// The table's music (LEVELn.MOD), and what PD.EXE plays of it for each thing it asks for.
  struct Sounds {
    std::array<u8, 18> jingles{};  ///< a jingle's place in the module
    std::array<u8, 8> tunes{};     ///< a tune's
    std::array<u8, 19> effects{};  ///< an effect's sample
    u8 mainTune = 0;               ///< the place played between balls
    u16 period = 0;                ///< the period the effects are played at
  };
  const Sounds& sounds() const { return sounds_; }
  const Bytes& music() const { return music_; }

  /// The flippers and what hides the ball, put into Party Land's memory before it starts.
  void lay(Engine& engine) const;
  /// The picture's colours, put in once it has started.
  void colour(Engine& engine) const;
  /// Ignition's banner for the menu: Pinball Dreams' own, from the screen its tables are chosen on.
  MenuBanner banner() const;
  /// The picture in Party Land's size, 320 by 576.
  const Bytes& picture() const { return picture_; }
  /// PD.EXE's data as loaded, for the rules and the ball.
  const dreams::PdMemory& memory() const { return memory_; }
  /// The ball's maps: what PD.EXE holds in their segment, and the table's files for the two
  /// levels (the upper empty where there are no ramps).
  const Bytes& mapSegment() const { return mapSegment_; }
  const Bytes& lowerMap() const { return lowerMap_; }
  const Bytes& upperMap() const { return upperMap_; }
  /// Ignition's ball, in its own colours.
  const BallSprite& ball() const { return ball_; }
  /// Ignition's own pictures of its flippers, left then right, each from at rest to raised.
  const std::vector<std::vector<TableScreen::Bat>>& bats() const { return bats_; }
  /// Where a flipper turns about, in Dreams' dots (x, and y from the top of the picture), found
  /// from its pictures: PD.EXE draws it as five of them and has no axis of its own to read.
  std::array<int, 2> flipperAxis(int side) const { return axes_.at(static_cast<std::size_t>(side)); }

 private:
  int table_ = 0;
  Bytes picture_;
  std::array<u8, 768> palette_{};  ///< 6 bits a part, as the video card takes them
  dreams::PdMemory memory_;
  BallSprite ball_;
  Sounds sounds_;
  Bytes music_;
  Bytes title_;                         ///< PDTIT.VGA: the four tables' banners, one under another
  std::array<u8, 768> titleColours_{};  ///< and their colours, 6 bits a part
  Bytes mapSegment_, lowerMap_, upperMap_;
  Bytes cover_;  ///< what of the picture hides a ball under it, empty without ramps
  std::vector<std::vector<TableScreen::Bat>> bats_;
  std::array<std::array<int, 2>, 2> axes_{};
};

}  // namespace encore
