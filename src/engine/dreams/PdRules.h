#pragma once
// Pinball Dreams' rules (PD.EXE), rewritten: what the ball has hit, the scores, the event
// objects and the lamps. The state is PD.EXE's data segment, at its own addresses, and the
// tables' lists are read from it, so that the referee (tools/oracle/dreams.cpp) can compare
// the two byte for byte. Each routine says where it is in the program ("pd:306c").
//
// Nothing here knows how the ball moves: it is told where the ball is, in the collision map's
// dots, and which line of the map it crossed (docs/dreams.md).
#include <array>
#include <filesystem>

#include "core/Types.h"

namespace encore::dreams {

/// PD.EXE's data segment, and the lamps' colours from the segment before it.
struct PdMemory {
  static constexpr std::size_t kSize = 0x10000;
  std::array<u8, kSize> data{};
  Bytes colours;  ///< segment 070c

  static PdMemory load(const std::filesystem::path& exe);

  u8 b(u16 at) const { return data[at]; }
  u16 w(u16 at) const { return static_cast<u16>(data[at] | (data[static_cast<u16>(at + 1)] << 8)); }
  void b(u16 at, u8 v) { data[at] = v; }
  void w(u16 at, u16 v) {
    data[at] = static_cast<u8>(v);
    data[static_cast<u16>(at + 1)] = static_cast<u8>(v >> 8);
  }
};

/// The places in the data segment that are named outside the rules.
namespace at {
constexpr u16 tableNumber = 0x9bdf;  ///< 0 Ignition
constexpr u16 ballX = 0x9c4a, ballY = 0x9c4c;
constexpr u16 mapEvent = 0x9c14;  ///< the number on the line just crossed, FFh none
constexpr u16 ballHeld = 0x8f6d;  ///< a hole has the ball
constexpr u16 lockPending = 0x8f61, ballLocked = 0x8f62;
constexpr u16 bonusHeld = 0x8f6f, extraBall = 0x8f6e;
/// Where a hole gives the ball out and how fast: the places in quarters of a map dot, the
/// speeds in 1024ths of a dot a step.
constexpr u16 releaseX = 0x9c27, releaseY = 0x9c2a, releaseVx = 0x9c2e, releaseVy = 0x9c30;
constexpr u16 playerIndex = 0x64de, playerCount = 0x64df, playerRecord = 0x64e0, playerBit = 0x64e2;
constexpr u16 players = 0x89b8;  ///< eight records
constexpr u16 playerSize = 0x98;
constexpr u16 score = 0, bonus = 8;  ///< in a player's record: BCD, the low byte first
constexpr u16 hitRects = 0x64f3, lanesA = 0x64f5, lanesB = 0x64f7;  ///< point at the lists
constexpr u16 holes = 0x9c19;                                        ///< points at the list by map event
constexpr u16 eventTop = 0x6563, eventStack = 0x8fa8;
constexpr u16 lampColours = 0x8e9c, lampCount = 0x8e96;  ///< three bytes a lamp, from colour 40h
constexpr u16 clock = 0x9bb8;
}  // namespace at

class PdRules {
 public:
  explicit PdRules(PdMemory& memory) : m(memory) { line_.fill(' '); }

  /// The table's lists and lamps (pd:07a9 or 0901, and pd:0e08), and the first player. The
  /// table is PD.EXE's number: 0 Ignition, 1 Steel Wheel.
  void setup(int table = 0);
  void newGame();  ///< what a table does at the start of a game beyond its set-up (pd:4338)
  /// The ball gone up onto the ramps or come down, which have their own things to hit (pd:2183).
  void setLevel(bool upper);
  /// Whose turn it is, from 0.
  void setPlayer(int player);
  /// A frame of play (pd:1476, without what only draws): the ball's place and the line it
  /// crossed are in ballX, ballY and mapEvent.
  void frame();
  /// Whether the frame's end waits on a countdown, which takes frames of its own: nothing
  /// else of the rules runs until it is over (the program stands in a loop of its own).
  bool busy() const { return counting_ != 0; }
  /// What the display shows: a line of twenty characters, in the program's codes.
  using Line = std::array<u8, 20>;
  const Line& line() const { return line_; }
  /// The display's turn of a frame, which frame() takes itself (pd:2c65): the message running,
  /// else after a while without score the table's own texts, else the player and the score.
  /// Called alone, with no game on, for those texts.
  void display();
  /// The ball put at its start, in the plunger's lane (pd:1b23).
  void toStart();
  /// A new ball (pd:1b57): what does not carry over from the last is put right.
  void newBall();
  /// The same, and before it everything a player's turn starts from (pd:0fe0): the targets
  /// standing again, the objects and their timers as they were, a lamp picked at random, and
  /// the player's own lamps lit. A ball served while another is locked wants newBall alone.
  void resetBall();
  /// A locked ball given back, in place of the one that has drained (pd:189b). It stays held
  /// until ballHeld and lockPending are cleared.
  void releaseLocked();
  /// Whether there is something to hit where the ball's middle is.
  bool touches(int x, int y) const;

 private:
  u8 bit() const { return m.b(at::playerBit); }
  void updateTexts();                                    // pd:3962
  bool message(u16 message, bool starting);              // pd:2d49, pd:2d51: false once over
  void showText(u16 text);                               // pd:2eb3
  void showNumber(u16 bcd, unsigned column, unsigned bytes);  // pd:2f30
  void put(unsigned column, u8 c);                       // pd:2a9e
  void addBcd(u16 to, u16 from);  // pd:422b
  void standTargetsUp(u16 rects);  // pd:1ae8
  void lampsOffPlayer();           // pd:1c1b
  void resetObjects();             // pd:1c6c
  void pickRandomLamp();           // pd:3336
  void stopTimers();               // pd:2c4f
  void lampsOfPlayer();            // pd:1d67

  void objectTimers();                        // pd:2c17
  void hitRects();                            // pd:306c
  void lanes(u16 list, u8 sound);             // pd:3121, pd:3119
  void lightHit();                            // pd:316d
  void markHit();                             // pd:3188
  void addHitScore();                         // pd:31c0
  void mapEvent(u8 code);                     // pd:3212
  void groupTick();                           // pd:3362
  void runEvents();                           // pd:33b3
  void finishFrame();                         // the rest of pd:1476, after the events
  void beginCountdown();                      // pd:3f53
  bool countdownStep();                       // pd:3fc1
  void countObject(u16& di);                  // pd:34f5
  void offerMessage(u16 di, u16 message);     // pd:34d7
  void runEvent(u16 object);                  // pd:3a38
  u16 pushEvent(u16 di);                      // pd:3a4f
  bool handle(u16 handler, u16 di);           // the routine at an object's +16h: true when done
  bool roulette();                            // pd:3e71
  void lamps();                               // pd:2c01
  void blinkLamps();                          // pd:3556
  void updateLamps();                         // pd:35b8
  void lampColour(u16 lamp, u16 from);        // pd:418e, pd:41bf
  void lampChains();                          // pd:36a2
  void lampRows();                            // pd:374c
  void targetsDone();                         // pd:3790
  void groupDone();                           // pd:37d3
  void clearTargets();                        // pd:382f
  void blinkGroup();                          // pd:385b
  void rotateLamps();                         // pd:38aa
  void standingTargets();                     // pd:38e5
  void holdBall();                            // pd:3915
  void clearHits();                           // pd:2bcc

  PdMemory& m;
  Line line_{};
  u16 counting_ = 0;  ///< the object whose countdown is running
  int wait_ = 0;      ///< frames still to stand, once it has counted down
};

}  // namespace encore::dreams
