#include "engine/dreams/DreamsTable.h"

#include <utility>
#include <algorithm>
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
/// PD.EXE's steps a second (three a frame, seventy frames), and this engine's frames.
constexpr int kStepsASecond = 210, kFramesASecond = 60;
/// Where PD.EXE keeps the keys held, a bit each, and what tells of the ball and the flippers.
constexpr u16 kKeys = 0x9b91, kState = 0x8f5f, kDrained = 0x8f94, kLevel = 0x7c4b;
constexpr u16 kLeftPicture = 0x9c04, kRightPicture = 0x9c0c;
constexpr u16 kTilted = 9;       ///< the state too many nudges leave (pd:11ea)
constexpr int kBatPictures = 17;  ///< the flippers' places from rest to raised
/// The jingles by their numbers in PD.EXE's lists, which mean the same on every table.
constexpr u8 kPlayJingle = 0, kPlungerJingle = 1, kWarnJingle = 9, kNewGameJingle = 3, kExtraBallJingle = 4,
             kGameOverJingle = 5, kQuietJingle = 6, kAfterHighScoreJingle = 12;
constexpr u8 kDemoTune = 0, kHighScoreTune = 1;

ForeignModule moduleOf(const DreamsData::Sounds& sounds) {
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

DreamsTable::DreamsTable(ByteView prg, const DreamsData& data)
    : PartyLand(prg), table_(data.table()), start_(data.memory()), data_(data), sounds_(data.sounds()), module_(moduleOf(sounds_)) {
  start_.b(kSoundRequest, 0xff);  // nothing asked for yet (pd:0026)
  start_.b(kJingleRequest, 0xff);
  memory_ = std::make_unique<dreams::PdMemory>(start_);
  rules_ = std::make_unique<dreams::PdRules>(*memory_);
  rules_->setup(table_);
  ball_ = std::make_unique<dreams::PdPhysics>(*memory_);
  ball_->load(data.mapSegment(), data.lowerMap(), data.upperMap());
  ball_->setup(table_);
  ownPhysics = [this] { ballTime(); };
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
    rules_->newGame();
    ball_ = std::make_unique<dreams::PdPhysics>(*memory_);
    ball_->load(data_.mapSegment(), data_.lowerMap(), data_.upperMap());
    ball_->setup(table_);
    held_ = releasing_ = false;
    owed_ = steps_done_ = 0;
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
  held_ = releasing_ = false;
  if (ball_) ball_->mapCode(0xfd);  // the playfield's map and lists again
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
    // (the flippers and the plunger are sounded by the engine as their keys are read)
    if (effect < sounds_.effects.size() && effect != kFlipperEffect && effect != kLaunchEffect && sounds_.effects[effect] != 0)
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
    B(at::ballLost) = 0;
    memory_->b(kDrained, 0);
    held_ = releasing_ = true;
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
  ball_->mapCode(0xfd);
  rules_->toStart();
  rules_->newBall();  // (with a ball locked, only what is the ball's own)
  memory_->b(kDrained, 0);
  held_ = false;
  B(var::ballHidden) = kSet;
  B(at::ballUntouched) = kSet;
  parkBall();
  startBall();
  B(var::scoredThisBall) = kSet;
  // the lock's jingle goes on, and the plunger's music after it
  song_ = waitPlace();
  if (B(at::musicRepeats) != 0) B(at::musicNext) = static_cast<u8>(ForeignModule::kOwn + waitPlace());
  memory_->b(kSoundRequest, kNewBallEffect);
}

void DreamsTable::giveKeys() {
  dreams::PdMemory& m = *memory_;
  const auto key = [&](u16 at_, u8 bit, bool held) {
    m.b(at_, static_cast<u8>(held ? m.b(at_) | bit : m.b(at_) & ~bit));
  };
  const bool live = B(at::flippersLive) != 0;
  key(kKeys + 5, 0x04, live && (B(at::keys) & keyBits::leftFlipper));
  key(kKeys + 6, 0x40, live && (B(at::keys) & keyBits::rightFlipper));
  key(kKeys + 7, 0x02, B(at::spaceHeld) != 0);
  key(kKeys + 10, 0x01, B(at::plungerHeld) != 0);
}

void DreamsTable::takeBall() {
  dreams::PdMemory& m = *memory_;
  // 24 bits, in 1024ths of a dot
  const auto place = [&](u16 at_) { return static_cast<i32>(m.w(at_) | (static_cast<u32>(m.b(static_cast<u16>(at_ + 2))) << 16)) << 8 >> 8; };
  const i32 x = place(0x9c26) - kMiddle * 1024, y = place(0x9c29) + (kTop - kMiddle) * 1024;
  W(at::ballX) = static_cast<u16>(x >> 10);
  W(at::ballY) = static_cast<u16>(y >> 10);
  W(at::ballXFixed) = static_cast<u16>(x);
  W(at::ballXFixed, 2) = static_cast<u16>(x >> 16);
  W(at::ballYFixed) = static_cast<u16>(y);
  W(at::ballYFixed, 2) = static_cast<u16>(y >> 16);
  // (the speeds are PD.EXE's, by its own step: nothing here moves the ball by them)
  W(at::ballVx) = m.w(0x9c2e);
  W(at::ballVy) = m.w(0x9c30);
  B(at::layer) = m.b(kLevel) == 0xc0 ? layers::ramps : layers::playfield;
  for (int side = 0; side < 2; ++side) {
    const u16 record = static_cast<u16>(A(at::flippers) + side * flipperRec::size);
    auto field = [&](u16 o) -> decltype(auto) { return nativeW(static_cast<u16>(record + o)); };
    const int at_ = m.b(side == 0 ? kLeftPicture : kRightPicture), last = kBatPictures - 1;
    field(flipperRec::picture) = static_cast<u16>((at_ * field(flipperRec::lastPicture) + last / 2) / last);
    field(flipperRec::position) = static_cast<u16>((at_ * field(flipperRec::lastPosition) + last / 2) / last);
  }
}

void DreamsTable::ballTime() {
  nudgeAndFlippers();  // (the table's shake as it is drawn; the flippers are set below)
  playRequests();
  if (B(var::betweenBalls) == kSet) return;  // the engine is counting the bonus
  giveKeys();
  W(at::tiltCounter) = 0;  // Dreams counts the nudges itself
  const bool away = B(var::ballHidden) == kSet && !held_;  // put away by the engine
  for (owed_ += kStepsASecond; owed_ >= kFramesASecond; owed_ -= kFramesASecond) {
    // (a countdown on the display stands the whole program still but for itself)
    if (!rules_->busy() && !away) ball_->step();
    if (++steps_done_ < 3) continue;
    steps_done_ = 0;
    pdFrame();
    playRequests();
  }
  if (!away) takeBall();
  const dreams::PdPhysics::Felt felt = std::exchange(ball_->felt, {});
  feel_.bumper |= felt.bumper;
  feel_.sling |= felt.sling;
  feel_.nudge |= felt.nudge;
  if (felt.launch) feel_.launch = felt.launch;
}

void DreamsTable::pdFrame() {
  dreams::PdMemory& m = *memory_;
  rules_->setPlayer(std::clamp<int>(B(var::player), 1, 8) - 1);
  m.b(0x8e93, B(at::tilted) == kSet ? 0xff : 0);
  if (!rules_->busy()) {
    m.w(pd::clock, static_cast<u16>(m.w(pd::clock) + 1));
    if (B(var::ballHidden) != kSet || held_) {
      ball_->picture();
      ball_->nudge();
      ball_->plunger();
      if (m.w(kState) == kTilted) {
        m.w(kState, 0);
        if (B(at::tilted) != kSet && B(at::noTilt) != kSet) {
          B(at::tilted) = kSet;
          feel_.tilt = true;
          todo(at::tableTilt);
        }
      }
      if (m.b(kDrained) == 0xff && B(at::ballLost) != kSet) {
        B(at::ballLost) = kSet;
        feel_.drain = true;
      }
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
}

void DreamsTable::ruleFrame() {
  if (B(var::betweenBalls) == kSet) return;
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

  // the rules hold the ball and give it out again where it is to go; here it is only hidden
  const bool hold = m.b(pd::ballHeld) != 0 || rules_->busy();
  if (hold && !held_ && B(var::ballHidden) != kSet) {
    held_ = true;
    B(var::ballHidden) = kSet;
  }
  if (held_ && !hold) {
    held_ = false;
    B(var::ballHidden) = 0;
    takeBall();
  }
}

}  // namespace encore
