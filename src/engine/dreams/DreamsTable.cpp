#include "engine/dreams/DreamsTable.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>

namespace encore {
namespace {

namespace var = party::var;
namespace pd = dreams::at;

constexpr int kWidth = 320, kRows = 512;
/// The map's dots to this table's: the ball's middle is 7 from the corner the engine keeps.
constexpr int kMiddle = 7, kTop = 576 - kRows;
/// Left of this (the engine's place of the ball, its corner) the ball is out of the plunger's lane.
constexpr int kLane = 280;
/// How long a lock takes.
constexpr int kLockFrames = 60;

/// The rules' requests in PD.EXE's data: an effect and a jingle, FFh none.
constexpr u16 kSoundRequest = 0x8769, kJingleRequest = 0x876a;
/// The jingles by number: the two that are the music of play, and those the engine asks for.
constexpr u8 kPlayMusic = 0, kPlungerMusic = 1, kLostBall = 7;
/// The effects by number.
constexpr u8 kFlipperEffect = 3, kNewBallEffect = 5, kLaunchEffect = 7, kCountEffect = 0x10;
/// The period's clock: PD.EXE's driver counts it a little faster than the Amiga's does (pd:CODE,
/// sound segment 1c0d:4d61).
constexpr u32 kSoundClock = 3600000;
/// Above this (in map dots) a ball at rest is nobody's doing.
constexpr int kUpperTable = 200;
/// The jingles by their numbers in PD.EXE's lists, which mean the same on every table.
constexpr u8 kPlayJingle = 0, kPlungerJingle = 1, kWarnJingle = 9, kNewGameJingle = 3, kExtraBallJingle = 4,
             kGameOverJingle = 5, kQuietJingle = 6, kAfterHighScoreJingle = 12;
constexpr u8 kDemoTune = 0, kHighScoreTune = 1;

ForeignModule moduleOf(const DreamsSpike::Sounds& sounds) {
  const auto& j = sounds.jingles;
  const u8 demo = sounds.tunes[kDemoTune];
  ForeignModule m;
  m.places.fill(j[kPlayJingle]);
  // what Party Land's program plays at its own places, at the table's
  const std::pair<int, u8> places[] = {{0, j[kPlungerJingle]},        {7, j[kGameOverJingle]},
                                       {8, demo},                     {9, static_cast<u8>(demo + 1)},
                                       {13, sounds.tunes[kHighScoreTune]},
                                       {48, j[kQuietJingle]},         {49, j[kWarnJingle]},
                                       {55, j[kNewGameJingle]},       {58, j[kExtraBallJingle]},
                                       {60, j[kAfterHighScoreJingle]}, {62, j[kQuietJingle]}};
  for (const auto& [from, to] : places) m.places[static_cast<std::size_t>(from)] = to;
  m.places[6] = m.places[39] = sounds.mainTune;  // a ball lost, and its bonus counted
  // Party Land's samples, by what they are used for: the flippers, the spring, a ball served
  // or lost, and the bonus counted.
  m.samples[25] = sounds.effects[kFlipperEffect];
  m.samples[30] = sounds.effects[kLaunchEffect];
  m.samples[28] = sounds.effects[kNewBallEffect];
  m.samples[7] = sounds.effects[kCountEffect];
  m.period = sounds.period;
  m.clock = kSoundClock;
  return m;
}

/// The engine's twelve digits, the highest first, as the rules keep a score: the other way.
void packed(dreams::PdMemory& m, u16 to, const u8* from) {
  for (u16 i = 0; i < 6; ++i)
    m.b(static_cast<u16>(to + i), static_cast<u8>(from[11 - 2 * i] | from[10 - 2 * i] << 4));
}

/// A player's score or bonus as the rules keep it (six bytes, two digits to each, the lowest
/// first) into the engine's twelve digits, the highest first.
void digits(const dreams::PdMemory& m, u16 from, u8* to) {
  for (u16 i = 0; i < 6; ++i) {
    const u8 two = m.b(static_cast<u16>(from + i));
    to[11 - 2 * i] = two & 0x0f;
    to[10 - 2 * i] = two >> 4;
  }
}

}  // namespace

DreamsTable::DreamsTable(ByteView prg, const DreamsSpike& spike)
    : PartyLand(prg), events_(spike.events()), table_(spike.table()), start_(spike.memory()), sounds_(spike.sounds()), module_(moduleOf(sounds_)) {
  start_.b(kSoundRequest, 0xff);  // nothing asked for yet (pd:0026)
  start_.b(kJingleRequest, 0xff);
  memory_ = std::make_unique<dreams::PdMemory>(start_);
  rules_ = std::make_unique<dreams::PdRules>(*memory_);
  rules_->setup(table_);
  // The table's own traps in place of Party Land's (Engine::freeTrappedBall): the top of the table,
  // where a ball can balance on a post between the lanes, or on a one-way line and the wall
  // under it. A nudge there rolls it off. (Steel Wheel's are seen to in ruleFrame.)
  if (table_ == 0) traps_ = {{96, 90, 200, 114, 256}};
  else traps_ = {};
  bumpersScore = false;  // Dreams scores them with what it scores everything with
  // Party Land's words for a lost ball, in every place its program has them: ours
  constexpr std::string_view theirs = "GETTING SICK HUH", ours = "   BALL LOST    ";
  static_assert(theirs.size() == ours.size());
  for (u32 at = 0; at + theirs.size() <= 0x10000; ++at) {
    std::size_t i = 0;
    while (i < theirs.size() && nativeB(static_cast<u16>(at + i)) == static_cast<u8>(theirs[i])) ++i;
    if (i == theirs.size())
      for (i = 0; i < ours.size(); ++i) nativeB(static_cast<u16>(at + i)) = static_cast<u8>(ours[i]);
  }
  bind(party::routines::tableNewGame, [this] {
    *memory_ = start_;
    rules_ = std::make_unique<dreams::PdRules>(*memory_);
    rules_->setup(table_);
    upper_ = false;
    held_ = hole_ = onLine_ = releasing_ = false;
    newGameTable();
  });
  bind(party::routines::tableFrame, [this] {
    everyFrame();
    ruleFrame();
  });
  bind(party::routines::tableFlipperPressed, [this] {  // a flipper moves the lamps along
    if (B(var::flipperPressed) != kSet) return;
    B(var::flipperPressed) = 0;
    memory_->b(0x8f93, 0xff);
  });
  // Steel Wheel's first bumper stands right under a lane, and this engine's kick from its top
  // is straight up: the ball came down on it and went up again for good. Such a kick leans.
  bind(party::routines::tableBumper, [this] {
    if (table_ != 1 || std::abs(W(at::ballVx).s()) >= 200) return;
    leanLeft_ = !leanLeft_;
    W(at::ballVx) = static_cast<u16>(W(at::ballVx).s() + (leanLeft_ ? -300 : 300));
  });
  bind(party::routines::tableDrained, [this] { ballDrained(); });
  // Dreams has no match: a game over goes straight on to the best scores (pd:1926)
  bind(at::match, [this] {
    B(at::player) = 1;
    goTo(A(at::scriptPostMatch));
  });
  afterDisplay = [this] { showLine(); };
}

void DreamsTable::clearBall() {
  // (not Party Land's: that stands its drop targets up in the walls, which are Ignition's)
  B(var::layer) = layers::playfield;
  B(var::holdBonus) = 0;
  B(var::scriptDone) = kSet;
  B(var::bonusMultiplier) = 1;
  W(var::bonusTimes) = 1;
  stopBlinks();
  if (rules_) {
    rules_->setPlayer(std::clamp<int>(B(var::player), 1, 8) - 1);
    rules_->resetBall();
  }
  held_ = hole_ = onLine_ = releasing_ = false;
  if (rules_ && upper_) rules_->setLevel(false);
  upper_ = false;
  lockFrames_ = 0;
  song_ = waitPlace();  // (the engine starts it, as the ball is served)
}

void DreamsTable::jingle(u8 number) {
  if (number >= sounds_.jingles.size()) return;
  u8 place = sounds_.jingles[number];
  const bool music = number == kPlayMusic || number == kPlungerMusic;
  if (music) {
    song_ = place;
    if (B(at::musicOff) != 0) place = quietPlace();
  }
  // a jingle is played once and goes back to the music: the sixth to the tune between balls,
  // the fifth to the first tune (pd:CODE:2075 module_callback)
  B(at::musicRepeats) = music ? 0 : 1;
  B(at::musicNext) = static_cast<u8>(ForeignModule::kOwn + (number == 6 || number == kLostBall ? sounds_.mainTune
                                                            : number == 5                      ? sounds_.tunes[0]
                                                                                               : song_));
  B(at::jingleEnded) = 0;
  B(at::jingleEndedRules) = 0;
  sound->jump(static_cast<u16>(ForeignModule::kOwn + place));
}

u8 DreamsTable::waitPlace() const { return sounds_.jingles[kPlungerJingle]; }
u8 DreamsTable::quietPlace() const { return sounds_.jingles[kQuietJingle]; }

void DreamsTable::playRequests() {
  dreams::PdMemory& m = *memory_;
  // one a frame, a jingle before an effect (pd:CODE:6ef7)
  if (const u8 number = m.b(kJingleRequest); number != 0xff) {
    m.b(kJingleRequest, 0xff);
    if (number & 0x80) {  // the tune between balls
      B(at::musicRepeats) = 0;
      sound->jump(static_cast<u16>(ForeignModule::kOwn + sounds_.mainTune));
    } else {
      jingle(number);
    }
  } else if (const u8 effect = m.b(kSoundRequest); effect != 0xff) {
    m.b(kSoundRequest, 0xff);
    if (effect < sounds_.effects.size() && sounds_.effects[effect] != 0)
      sound->effect(static_cast<u8>(ForeignModule::kOwnSample | sounds_.effects[effect]), 0, 0, 4);
  }
}

bool DreamsTable::extraBallOwed() { return memory_->b(pd::extraBall) != 0; }

void DreamsTable::sameBallAgain() {
  memory_->b(pd::extraBall, 0);
  goTo(A(at::scriptShootAgain));
}

void DreamsTable::ballDrained() {
  dreams::PdMemory& m = *memory_;
  // PD.EXE still says a ball is locked after it has given the last one back (its list of locks
  // ends in FFFFh, which it reads as a full one), and would then give back a ball from nowhere:
  // only a lock with a ball in it counts here.
  bool locked = false;
  for (u16 lock = m.w(0x8990); !(m.w(lock) & 0x8000); lock = static_cast<u16>(lock + 6))
    locked = locked || (m.w(static_cast<u16>(lock + 4)) & 0x8000) != 0;
  if (B(at::tilted) != kSet && m.b(pd::ballLocked) != 0 && locked) {  // a locked ball comes back in its place
    rules_->releaseLocked();
    B(at::ballLost) = 0;
    B(var::ballHidden) = kSet;
    placeBall(party::spots::dropZone);
    held_ = hole_ = releasing_ = true;
    lockFrames_ = 0;
    return;
  }
  // a held bonus is counted twice over (pd:1793)
  if (m.b(pd::bonusHeld) != 0) {
    m.b(pd::bonusHeld, 0);
    B(var::bonusMultiplier) = static_cast<u8>(B(var::bonusMultiplier) * 2);
  }
  B(var::scoredThisBall) = kSet;  // (Party Land gives back a ball that scored nothing: not Ignition)
  drained();
  jingle(kLostBall);
}

void DreamsTable::serveAfterLock() {
  rules_->newBall();  // (with a ball locked, only what is the ball's own)
  held_ = hole_ = onLine_ = false;
  B(var::ballHidden) = kSet;
  B(at::ballUntouched) = kSet;
  placeBall(kw(at::serveXInsn, 4), kw(at::serveYInsn, 4));
  startBall();
  B(var::scoredThisBall) = kSet;
  // the lock's jingle goes on, and the plunger's music after it
  song_ = waitPlace();
  if (B(at::musicRepeats) != 0) B(at::musicNext) = static_cast<u8>(ForeignModule::kOwn + waitPlace());
  memory_->b(kSoundRequest, kNewBallEffect);
}

void DreamsTable::ruleFrame() {
  playRequests();
  if (B(var::betweenBalls) == kSet) return;  // the engine is counting the bonus
  // What Party Land's triggers say of the plunger's lane: once the ball is out of it, the
  // display shows the score and the game's own tune plays.
  if (B(var::ballHidden) != kSet && W(at::ballX).s() < kLane) {
    B(var::ballOnPlunger) = 0;
    if (B(var::ballUntouched) == kSet) {
      B(var::ballUntouched) = 0;
      B(var::playersMayJoin) = 0;
      B(var::specialPlungerEvent) = 0;
      B(var::partyOn) = 0;
      memory_->b(kJingleRequest, kPlayMusic);
    }
  }
  dreams::PdMemory& m = *memory_;
  rules_->setPlayer(std::clamp<int>(B(var::player), 1, 8) - 1);
  m.b(0x8e93, B(at::tilted) == kSet ? 0xff : 0);
  m.w(pd::clock, static_cast<u16>(m.w(pd::clock) + 1));

  // up on the ramps the rules have other things to hit
  if (const bool upper = B(at::layer) == layers::ramps; upper != upper_) {
    upper_ = upper;
    rules_->setLevel(upper);
    onLine_ = false;
  }
  if (!rules_->busy()) {
    const int x = W(at::ballX).s() + kMiddle, y = W(at::ballY).s() + kMiddle - kTop;
    const bool free = !held_ && B(var::ballHidden) != kSet;
    int atX = 0, atY = 0;  // (nowhere, for a ball that has not moved, as the program has it)
    if (free && (x != lastX_ || y != lastY_)) {
      crossLines(x, y);
      atX = x, atY = y;
      // a thing touched and left again between two frames is found among the sub-steps
      for (std::size_t i = kSteps - std::min<std::size_t>(stepsKept_, 4); i < kSteps; ++i) {
        const int sx = steps_[i].x / 1024 + kMiddle, sy = steps_[i].y / 1024 + kMiddle - kTop;
        if (rules_->touches(sx, sy)) atX = sx, atY = sy;
      }
      m.b(0x9bf4, 0);
    }
    // Steel Wheel's top lanes have round posts between them, where this engine's ball balances
    // and Dreams' does not: one still for two seconds up there is rolled off
    still_ = free && x == lastX_ && y == lastY_ && y < kUpperTable ? still_ + 1 : 0;
    if (table_ == 1 && still_ >= 120) {
      still_ = 0;
      leanLeft_ = !leanLeft_;
      W(at::ballVx) = static_cast<u16>(leanLeft_ ? -256 : 256);
    }
    lastX_ = x, lastY_ = y;
    if (free) {
      m.w(pd::ballX, static_cast<u16>(std::max(atX, 0)));
      m.w(pd::ballY, static_cast<u16>(std::max(atY, 0)));
    }
  }

  // the score is the engine's: the rules get it as it stands, to add to and to show
  const u16 player = m.w(pd::playerRecord);
  u8 score[12], after[12];
  for (u16 i = 0; i < 12; ++i) score[i] = B(at::score, i);
  packed(m, static_cast<u16>(player + pd::score), score);
  m.b(0x9be0, static_cast<u8>(4 - (B(at::ballDigit) - 0x37)));  // balls left, for "BALL n"
  rules_->frame();
  digits(m, static_cast<u16>(player + pd::score), after);
  if (!std::equal(after, after + 12, score)) {
    for (u16 i = 0; i < 12; ++i) B(at::score, i) = after[i];
    scored();
  }
  // the bonus and how many times it counts are for the engine to count when the ball is lost
  u8 bonus[12];
  digits(m, static_cast<u16>(player + pd::bonus), bonus);
  for (u16 i = 0; i < 12; ++i) B(var::bonus, i) = bonus[i];
  B(var::bonusMultiplier) = std::max<u8>(m.b(0x8f71), 1);

  for (u16 i = 0; i < m.w(pd::lampCount) * 3; ++i) colours()[0x40 * 3 + i] = m.b(static_cast<u16>(pd::lampColours + i));

  holdAndRelease();
}

void DreamsTable::showLine() {
  if (B(at::attract) == kSet)
    rules_->display();  // no game: the table's texts, as the program has them after a while
  else if (B(at::betweenBalls) == kSet || B(at::tilted) == kSet || W(at::task) == F(at::confirmQuitTask))
    return;  // the bonus, the best scores and the engine's questions are the engine's to show
  std::string text;
  for (const u8 c : rules_->line()) {
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')) text += static_cast<char>(c);
    else text += c == '<' ? '\\' : c == '>' ? ']' : ' ';  // (the engine's brackets)
  }
  write(text);
}

void DreamsTable::crossLines(int x, int y) {
  // along the way it came, a dot at a time; a line counts once until the ball is off it
  const int dx = x - lastX_, dy = y - lastY_;
  const int n = std::min(std::max(std::abs(dx), std::abs(dy)), 32);
  for (int i = 1; i <= n; ++i) {
    const int px = lastX_ + dx * i / n, py = lastY_ + dy * i / n;
    u8 event = 0;
    for (int side = 0; side < 2 && !event; ++side)  // (a sloping line's dots meet at corners)
      if (const Bytes& lines = events_[upper_ ? 1 : 0]; px + side >= 0 && py >= 0 && px + side < kWidth && static_cast<std::size_t>(py) * kWidth < lines.size())
        event = lines[static_cast<std::size_t>(py) * kWidth + px + side];
    if (event && !onLine_) memory_->b(pd::mapEvent, event);
    onLine_ = event != 0;
  }
}

void DreamsTable::holdAndRelease() {
  dreams::PdMemory& m = *memory_;
  lostParked_ = lostParked_ && !releasing_;
  // a lock: after a moment the drained ball's stand-in comes out of it, or a new ball is served
  if (m.b(pd::lockPending) == 0) {
    lockFrames_ = 0;
  } else if (!rules_->busy() && ++lockFrames_ >= kLockFrames) {
    lockFrames_ = 0;
    if (releasing_) {
      releasing_ = false;
      m.b(pd::lockPending, 0);
      m.b(pd::ballHeld, 0);
    } else {
      serveAfterLock();
      return;
    }
  }

  const bool hold = m.b(pd::ballHeld) != 0 || rules_->busy();
  if (hold && !held_ && B(var::ballHidden) != kSet) {
    held_ = true;
    B(var::ballHidden) = kSet;
  }
  if (held_ && m.b(pd::ballHeld) != 0) hole_ = true;
  if (held_ && !hold) {
    held_ = false;
    B(var::ballHidden) = 0;
    if (hole_) {
      hole_ = false;
      // (the program's speeds are by its step, of which it has three to this engine's four)
      const auto speed = [&](u16 where) { return static_cast<u16>(static_cast<i16>(static_cast<i16>(m.w(where)) * 3 / 4)); };
      placeBall(static_cast<u16>((m.w(pd::releaseX) >> 2) - kMiddle), static_cast<u16>((m.w(pd::releaseY) >> 2) + kTop - kMiddle));
      W(at::ballVx) = speed(pd::releaseVx);
      W(at::ballVy) = speed(pd::releaseVy);
      lastX_ = m.w(pd::releaseX) >> 2, lastY_ = m.w(pd::releaseY) >> 2;
    }
  }
}

}  // namespace encore
