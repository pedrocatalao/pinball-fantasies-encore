#pragma once
// A Pinball Dreams table on the Fantasies engine. It is Party Land's class with the rules taken out and
// Dreams' put in (PdRules): serving, draining, the bonus count, the players, the best scores,
// the display and the sound are Fantasies' own, unchanged. The score on the display is the
// engine's: what the rules add is added to it.
#include <memory>

#include "engine/dreams/DreamsData.h"
#include "engine/dreams/PdPhysics.h"
#include "engine/dreams/PdRules.h"
#include "engine/game/TableMusic.h"
#include "engine/table/PartyLand.h"

namespace encore {

class DreamsTable : public PartyLand {
 public:
  DreamsTable(ByteView prg, const DreamsData& data);
  /// The table's module in the place of Party Land's: what the engine's own calls play in it.
  const ForeignModule& module() const { return module_; }

 private:
  void clearBall() override;
  // As in PD.EXE: a ball served is put at its start, in the lane, but is not shown until the
  // wait for it is over.
  void parkBall() override { takeBall(), unseen_ = true; }
  void releaseBall() override { takeBall(), unseen_ = false; }
  bool ballUnseen() const override { return unseen_; }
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
  /// The ball's time for one of this engine's frames: PD.EXE's steps, three to each of its own
  /// frames, of which it has seventy a second to this engine's sixty.
  void ballTime();
  /// What follows the three steps of a frame of PD.EXE's: the nudge, the plunger and the rules.
  void pdFrame();
  /// The keys as PD.EXE keeps them.
  void giveKeys();
  /// The ball and the flippers as PD.EXE has them, into the engine to be drawn.
  void takeBall();
  /// The ball held in a hole, and let go.
  void holdAndRelease();

  const int table_;  ///< PD.EXE's number for it
  u8 waitPlace() const;   ///< the module's place for waiting on the plunger,
  u8 quietPlace() const;  ///< and for silence
  dreams::PdMemory start_;
  std::unique_ptr<dreams::PdMemory> memory_;
  std::unique_ptr<dreams::PdRules> rules_;
  std::unique_ptr<dreams::PdPhysics> ball_;
  const DreamsData& data_;
  int owed_ = 0;           ///< sixtieths of a step the ball is behind
  int steps_done_ = 0;     ///< of the three of a frame of PD.EXE's
  bool held_ = false;      ///< the rules have the ball
  bool releasing_ = false; ///< a locked ball is on its way back, in place of a drained one
  bool unseen_ = false;    ///< a ball served and waiting, not yet shown
  const DreamsData::Sounds& sounds_;
  ForeignModule module_;
  u8 song_ = 0;            ///< the module's place a jingle goes back to
  int lockFrames_ = 0;
};

}  // namespace encore
