#pragma once
// A Pinball Dreams table on the Fantasies engine. It is Party Land's class with the rules taken out and
// Dreams' put in (PdRules): serving, draining, the bonus count, the players, the best scores,
// the display and the sound are Fantasies' own, unchanged. The score on the display is the
// engine's: what the rules add is added to it.
#include <memory>

#include "engine/dreams/DreamsSpike.h"
#include "engine/dreams/PdRules.h"
#include "engine/game/TableMusic.h"
#include "engine/table/PartyLand.h"

namespace encore {

class DreamsTable : public PartyLand {
 public:
  DreamsTable(ByteView prg, const DreamsSpike& spike);
  /// The table's module in the place of Party Land's: what the engine's own calls play in it.
  const ForeignModule& module() const { return module_; }

 private:
  void clearBall() override;
  /// What the rules have asked to be heard since the last frame.
  void playRequests();
  /// The rules' line on the display, where the engine has nothing of its own to tell.
  void showLine();
  /// A jingle of the table's (its number in PD.EXE's list).
  void jingle(u8 number);
  bool extraBallOwed() override;
  void sameBallAgain() override;
  void ballDrained();
  /// A ball locked away: another is served to the plunger.
  void serveAfterLock();
  void ruleFrame();
  /// Which of the map's lines the ball has come to since the last frame.
  void crossLines(int x, int y);
  /// The ball held in a hole, and let go.
  void holdAndRelease();

  /// The line's number at each of the map's dots, 0 none: on the playfield, and on the ramps.
  const std::array<Bytes, 2>& events_;
  bool upper_ = false;  ///< the level the rules think the ball is on
  const int table_;     ///< PD.EXE's number for it
  int still_ = 0;          ///< frames the ball has not moved, high up the table
  bool leanLeft_ = false;  ///< which way the next straight kick of a bumper leans
  u8 waitPlace() const;   ///< the module's place for waiting on the plunger,
  u8 quietPlace() const;  ///< and for silence
  dreams::PdMemory start_;
  std::unique_ptr<dreams::PdMemory> memory_;
  std::unique_ptr<dreams::PdRules> rules_;
  int lastX_ = 0, lastY_ = 0;  ///< the ball's middle at the last frame, in the map's dots
  bool onLine_ = false;        ///< on a line already counted
  bool held_ = false;          ///< the rules have the ball
  bool hole_ = false;          ///< and will give it out again somewhere
  bool releasing_ = false;     ///< a locked ball is on its way back, in place of a drained one
  const DreamsSpike::Sounds& sounds_;
  ForeignModule module_;
  u8 song_ = 0;             ///< the module's place a jingle goes back to
  int lockFrames_ = 0;
};

}  // namespace encore
