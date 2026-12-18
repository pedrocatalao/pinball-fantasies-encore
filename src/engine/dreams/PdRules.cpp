#include "engine/dreams/PdRules.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

#include "core/Error.h"
#include "engine/data/MzImage.h"

namespace encore::dreams {
namespace {

/// PD.EXE's data segment as loaded, and the segment the lamps' colours are in.
constexpr u16 kDataSegment = 0x0a59, kDataLength = 40816, kColourSegment = 0x070c, kColourLength = 13520;

constexpr u16 kEnd = 0xffff;  ///< a list's end
bool negative(u16 v) { return (v & 0x8000) != 0; }

/// The processor's arithmetic on two decimal digits (add and daa, subtract and das).
u8 bcdAdd(unsigned a, unsigned b, unsigned& carry) {
  unsigned sum = a + b + carry;
  const bool half = (a & 0xf) + (b & 0xf) + carry > 0xf, full = sum > 0xff;
  const unsigned before = sum &= 0xff;
  if ((sum & 0xf) > 9 || half) sum += 6;
  carry = before > 0x99 || full ? 1 : 0;
  if (carry) sum += 0x60;
  return static_cast<u8>(sum);
}
u8 bcdSubtract(unsigned a, unsigned b, unsigned& borrow) {
  const bool half = (a & 0xf) < (b & 0xf) + borrow, full = a < b + borrow;
  unsigned left = (a - b - borrow) & 0xff;
  const unsigned before = left;
  borrow = full ? 1 : 0;
  if ((left & 0xf) > 9 || half) {
    if (left < 6) borrow = 1;
    left -= 6;
  }
  if (before > 0x99 || full) {
    left -= 0x60;
    borrow = 1;
  }
  return static_cast<u8>(left);
}

}  // namespace

PdMemory PdMemory::load(const std::filesystem::path& exe) {
  const MzImage mz = MzImage::load(exe);
  const ByteView data = mz.farBytes(kDataSegment, 0), colours = mz.farBytes(kColourSegment, 0);
  if (data.size() < kDataLength || colours.size() < kColourLength) throw DataError("PD.EXE is too short");
  PdMemory m;
  std::copy_n(data.begin(), kDataLength, m.data.begin());
  // the program clears what it has not loaded before it starts (pd:000c)
  std::fill(m.data.begin() + 0x894b, m.data.begin() + 0x9f6b, u8{0});
  m.colours.assign(colours.begin(), colours.begin() + kColourLength);
  return m;
}

void PdRules::setup(int table) {
  // pd:07a9, pd:0901, pd:0a59 and pd:0bb7, the tables' lists (Beat Box's has a word more; Nightmare's has not the four at 8998)
  struct Words { u16 to, value; };
  static constexpr Words kIgnition[55] = {
      {0x91bf, 0x1ea8}, {0x8e98, 0x1f68}, {0x8e9a, 0x201f}, {0x8e96, 0x003d}, {0x91c2, 0x0000}, {0x8e8a, 0x000a},
      {0x9c19, 0x4686}, {0x896a, 0x46a0}, {0x8972, 0x46b2}, {0x8974, 0x46c2}, {0x8976, 0x46fa}, {0x8978, 0x4722},
      {0x897a, 0x472c}, {0x897c, 0x4740}, {0x897e, 0x474a}, {0x8980, 0x475e}, {0x8982, 0x4768}, {0x8984, 0x4792},
      {0x8986, 0x3aea}, {0x8988, 0x4796}, {0x898a, 0x479a}, {0x898c, 0x47a0}, {0x898e, 0x47aa}, {0x8990, 0x47ac},
      {0x8992, 0x47b8}, {0x8994, 0x4806}, {0x8996, 0x4808}, {0x89a0, 0x1656}, {0x89a2, 0x7191}, {0x89a4, 0x69e3},
      {0x89a6, 0x69e3}, {0x896c, 0x6cca}, {0x896e, 0x6cdf}, {0x8970, 0x6cf4}, {0x8998, 0x01ee}, {0x899a, 0x013a},
      {0x899c, 0x0368}, {0x899e, 0x09da}, {0x89b4, 0x0e12}, {0x89b6, 0x0e3c}, {0x89aa, 0x6e9d}, {0x89ac, 0x6eb2},
      {0x89ae, 0x6ec7}, {0x89b0, 0x6edc}, {0x89b2, 0x6ef1}, {0x8e94, 0x00f5}, {0x91b8, 0x0026}, {0x91b6, 0xc000},
      {0x91bc, 0x003b}, {0x91ba, 0x0000}, {0x91c9, 0x000a}, {0x91ef, 0x0013}, {0x7cca, 0x7ccc}, {0x9c22, 0x0121},
      {0x9c24, 0x004c},
  };
  static constexpr Words kSteelWheel[55] = {
      {0x91bf, 0x20d6}, {0x8e98, 0x2196}, {0x8e9a, 0x2220}, {0x8e96, 0x002e}, {0x91c2, 0x0000}, {0x8e8a, 0x0014},
      {0x9c19, 0x4814}, {0x896a, 0x4836}, {0x8972, 0x46b2}, {0x8974, 0x46c2}, {0x8976, 0x48a2}, {0x8978, 0x48b6},
      {0x897a, 0x485c}, {0x897c, 0x487a}, {0x897e, 0x4884}, {0x8980, 0x4898}, {0x8982, 0x48c0}, {0x8984, 0x48da},
      {0x8986, 0x3e18}, {0x8988, 0x48de}, {0x898a, 0x48e0}, {0x898c, 0x48e8}, {0x898e, 0x48e6}, {0x8990, 0x48f0},
      {0x8992, 0x4902}, {0x8994, 0x4974}, {0x8996, 0x497a}, {0x89a0, 0x1656}, {0x89a2, 0x7191}, {0x89a4, 0x70bf},
      {0x89a6, 0x70bf}, {0x896c, 0x71a6}, {0x896e, 0x71bb}, {0x8970, 0x71d0}, {0x89aa, 0x7380}, {0x89ac, 0x7395},
      {0x89ae, 0x73aa}, {0x89b0, 0x73bf}, {0x89b2, 0x73d4}, {0x8998, 0x0ebc}, {0x899a, 0x0de8}, {0x899c, 0x1024},
      {0x899e, 0x1802}, {0x89b4, 0x0e12}, {0x89b6, 0x0e3c}, {0x8e94, 0x0113}, {0x91b8, 0x0026}, {0x91b6, 0xc000},
      {0x91bc, 0x003b}, {0x91ba, 0x0000}, {0x91c9, 0x000a}, {0x91ef, 0x0014}, {0x7cca, 0x7d30}, {0x9c22, 0x0129},
      {0x9c24, 0x004f},
  };
  static constexpr Words kBeatBox[56] = {
      {0x91bf, 0x22aa}, {0x8e98, 0x236a}, {0x8e9a, 0x2403}, {0x8e96, 0x0033}, {0x91c2, 0x0000}, {0x8e8a, 0x000a},
      {0x9c19, 0x498c}, {0x896a, 0x49ac}, {0x8972, 0x49bc}, {0x8974, 0x46c2}, {0x8976, 0x4a12}, {0x8978, 0x4a30},
      {0x897a, 0x49cc}, {0x897c, 0x49ea}, {0x897e, 0x49f4}, {0x8980, 0x4a08}, {0x8982, 0x4a3a}, {0x8984, 0x4a5e},
      {0x8986, 0x4148}, {0x8988, 0x4796}, {0x898a, 0x4a64}, {0x898c, 0x47a0}, {0x898e, 0x47aa}, {0x8990, 0x4a70},
      {0x8992, 0x4a7c}, {0x8994, 0x4acc}, {0x8996, 0x4ad0}, {0x89a0, 0x232c}, {0x89a2, 0x7635}, {0x89a4, 0x758d},
      {0x89a6, 0x758d}, {0x89a8, 0x75a2}, {0x896c, 0x769e}, {0x896e, 0x76b3}, {0x8970, 0x76c8}, {0x8998, 0x1cb4},
      {0x899a, 0x1c2a}, {0x899c, 0x1eae}, {0x899e, 0x255c}, {0x89b4, 0x1c2e}, {0x89b6, 0x1c34}, {0x89aa, 0x7809},
      {0x89ac, 0x7833}, {0x89ae, 0x781e}, {0x89b0, 0x7848}, {0x89b2, 0x785d}, {0x8e94, 0x0118}, {0x91b8, 0x0026},
      {0x91b6, 0xc000}, {0x91bc, 0x003b}, {0x91ba, 0x0000}, {0x91c9, 0x000a}, {0x91ef, 0x0014}, {0x7cca, 0x7d30},
      {0x9c22, 0x0127}, {0x9c24, 0x004e},
  };
  static constexpr Words kNightmare[] = {
      {0x91bf, 0x249c}, {0x8e98, 0x255c}, {0x8e9a, 0x2616}, {0x8e96, 0x003e}, {0x91c2, 0x0000}, {0x8e8a, 0x000a},
      {0x9c19, 0x4ade}, {0x896a, 0x4afc}, {0x8972, 0x4b0c}, {0x8974, 0x4b1c}, {0x8976, 0x4b68}, {0x8978, 0x4b86},
      {0x897a, 0x4b22}, {0x897c, 0x4b40}, {0x897e, 0x4b4a}, {0x8980, 0x4b5e}, {0x8982, 0x4b90}, {0x8984, 0x4bc0},
      {0x8986, 0x45b2}, {0x8988, 0x4bc4}, {0x898a, 0x4bc6}, {0x898c, 0x47a0}, {0x898e, 0x47aa}, {0x8990, 0x4bd0},
      {0x8992, 0x4be2}, {0x8994, 0x4c46}, {0x8996, 0x4c56}, {0x89a0, 0x3234}, {0x89a2, 0x7a7f}, {0x89a4, 0x79d7},
      {0x89a6, 0x79d7}, {0x89a8, 0x79ec}, {0x896c, 0x7abe}, {0x896e, 0x7ad3}, {0x8970, 0x7ae8}, {0x89aa, 0x7bc7},
      {0x89ac, 0x7bf1}, {0x89ae, 0x7bdc}, {0x89b0, 0x7c06}, {0x89b2, 0x7c1b}, {0x89b4, 0x29ca}, {0x89b6, 0x2a00},
      {0x8e94, 0x0109}, {0x91b8, 0x0026}, {0x91b6, 0xc000}, {0x91bc, 0x003b}, {0x91ba, 0x0000}, {0x91c9, 0x000a},
      {0x91ef, 0x0014}, {0x7cca, 0x7d30}, {0x9c22, 0x0129}, {0x9c24, 0x004f},
  };
  if (table < 0 || table > 3) throw DataError("that Dreams table is not ported");
  m.b(at::tableNumber, static_cast<u8>(table));
  const auto put = [&](const auto& words) {
    for (const auto& [to, value] : words) m.w(to, value);
  };
  if (table == 0) put(kIgnition);
  else if (table == 1) put(kSteelWheel);
  else if (table == 2) put(kBeatBox);
  else put(kNightmare);

  // pd:0e08, the lamps: each record its number, and every colour its unlit one
  const u16 count = m.w(at::lampCount);
  for (u16 i = 0; i < count; ++i) {
    const u16 lamp = static_cast<u16>(0x925d + i * 0x26);
    m.w(lamp, 0);
    m.w(static_cast<u16>(lamp + 0x22), i);
  }
  for (u16 i = 0; i < count * 3; ++i)
    m.b(static_cast<u16>(at::lampColours + i), m.colours.at(static_cast<std::size_t>(m.w(0x8e98)) + i));

  m.w(at::eventTop, at::eventStack);
  m.b(at::mapEvent, 0xff);
  m.b(at::playerCount, 1);
  setPlayer(0);
}

void PdRules::newGame() {
  if (m.b(at::tableNumber) == 3) m.b(0x3068 + 0x22, 0xff);  // pd:4338: Nightmare's own object, armed for all
}

void PdRules::setLevel(bool upper) {
  m.w(at::lanesA, m.w(upper ? 0x897c : 0x897a));
  m.w(at::lanesB, m.w(upper ? 0x8980 : 0x897e));
  m.w(at::hitRects, m.w(upper ? 0x8978 : 0x8976));
  m.b(0x7c4b, upper ? 0xc0 : 0x80);  // the level the ball is drawn at
}

void PdRules::setPlayer(int player) {
  m.b(at::playerIndex, static_cast<u8>(player));
  m.b(at::playerBit, static_cast<u8>(1 << player));
  m.w(at::playerRecord, static_cast<u16>(at::players + player * at::playerSize));
}

void PdRules::resetBall() {
  m.w(at::releaseVx, 0);
  m.w(at::releaseVy, 0);
  m.w(0x9c0f, 0);
  m.w(0x9c11, 9);
  for (u16 flag : {0x8f93, 0x8f95, 0x8f94, 0x9c36, 0x8e93, 0x9bfd}) m.b(flag, 0);
  m.b(at::mapEvent, 0xff);
  m.w(0x9bf0, 0);
  standTargetsUp(m.w(0x8976));
  standTargetsUp(m.w(0x8978));
  toStart();  // (which runs on into pd:1b57)
  newBall();
  lampsOffPlayer();
  resetObjects();
  pickRandomLamp();
  stopTimers();
  if (m.b(at::tableNumber) == 1) pushEvent(0x0de2);  // (Steel Wheel's own at a new ball: pd:42fb)
  if (m.b(at::tableNumber) == 3) {  // (and Nightmare's, which is then off for this player)
    pushEvent(0x2992);
    m.b(0x2d8e + 0x22, m.b(0x2d8e + 0x22) & static_cast<u8>(~bit()));
  }
  lampsOfPlayer();
}

void PdRules::toStart() {
  for (const auto& [from, to] : {std::pair<u16, u16>{0x91b6, 0x9c26}, {0x91ba, 0x9c29}}) {
    const auto start = static_cast<std::int32_t>(m.w(from) | (static_cast<u32>(m.w(static_cast<u16>(from + 2))) << 16)) >> 3;
    m.w(to, static_cast<u16>(start));
    m.b(static_cast<u16>(to + 2), static_cast<u8>(start >> 16));
  }
}

void PdRules::standTargetsUp(u16 rects) {
  for (u16 rect = rects; !negative(m.w(static_cast<u16>(rect + 8))); rect = static_cast<u16>(rect + 10))
    for (u16 target = m.w(m.w(static_cast<u16>(rect + 8)));;) {
      m.b(static_cast<u16>(target + 1), m.b(static_cast<u16>(target + 1)) & static_cast<u8>(~bit()));
      const u8 type = m.b(target) & 0x7f;
      if (type != 1 && type != 8) break;
      lamps();
      if (m.w(static_cast<u16>(target + 4)) == 0) break;
      target = m.w(static_cast<u16>(target + 4));
    }
}

void PdRules::lampsOffPlayer() {
  for (u16 list = m.w(0x8982); !negative(m.w(list)); list = static_cast<u16>(list + 2))
    for (u16 lamp = m.w(m.w(list));; lamp = m.w(static_cast<u16>(lamp + 6))) {
      m.b(lamp, m.b(lamp) & 0xfd);
      if (!(m.b(lamp) & 0x80)) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
      if (m.w(static_cast<u16>(lamp + 6)) == 0) break;
    }
}

void PdRules::resetObjects() {
  for (u16 list = m.w(0x8992); !negative(m.w(list)); list = static_cast<u16>(list + 2)) {
    const u16 object = m.w(list);
    if (m.b(static_cast<u16>(object + 1)) == 0) m.b(static_cast<u16>(object + 0x22), 0);
    if (m.b(object) == 0x1f) m.b(static_cast<u16>(object + 0x22), 0xff);
    if (m.b(static_cast<u16>(object + 0x23)) & 6) m.w(static_cast<u16>(object + 0x26), 0);
  }
  for (u16 list = m.w(0x8996); !negative(m.w(list)); list = static_cast<u16>(list + 2)) {
    const u16 object = m.w(list);
    if (m.b(static_cast<u16>(object + 1)) == 0 && m.b(object) != 0x2a)
      for (u16 i = 2; i <= 8; i += 2) m.w(static_cast<u16>(object + i), 0);
  }
}

void PdRules::pickRandomLamp() {
  u16 left = m.w(at::clock) & 7, at = m.w(0x898c), pick = 0;
  for (;;) {  // (none left to count stands for 65536)
    pick = m.w(at);
    at = static_cast<u16>(at + 2);
    if (negative(pick)) {
      at = m.w(0x898c);
      continue;
    }
    if (--left == 0) break;
  }
  const u16 lamp = m.w(static_cast<u16>(pick + 2));
  m.b(lamp, m.b(lamp) | 2);
  m.b(static_cast<u16>(lamp + 1), 0);
  m.b(static_cast<u16>(lamp + 3), 0);
  m.b(0x8f72, 0xff);
}

void PdRules::stopTimers() {
  for (u16 list = m.w(0x8994); !negative(m.w(list)); list = static_cast<u16>(list + 2)) m.w(static_cast<u16>(m.w(list) + 0x26), 0);
}

void PdRules::lampsOfPlayer() {
  for (u16 i = 0; i < m.w(at::lampCount) * 3; ++i)
    m.b(static_cast<u16>(at::lampColours + i), m.colours.at(static_cast<std::size_t>(m.w(0x8e98)) + i));
  for (u16 list = m.w(0x8982); !negative(m.w(list)); list = static_cast<u16>(list + 2))
    for (u16 lamp = m.w(m.w(list));; lamp = m.w(static_cast<u16>(lamp + 6))) {
      if (m.b(static_cast<u16>(lamp + 1)) & bit()) lampColour(m.w(static_cast<u16>(lamp + 4)), m.w(0x8e9a));
      if (m.w(static_cast<u16>(lamp + 6)) == 0) break;
    }
}

void PdRules::releaseLocked() {
  u16 lock = m.w(0x8990);
  while (!negative(m.w(static_cast<u16>(lock + 4)))) lock = static_cast<u16>(lock + 6);
  m.w(static_cast<u16>(lock + 4), 0);
  if (const u16 lamp = m.w(static_cast<u16>(lock + 2))) {
    m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
    m.b(lamp, m.b(lamp) & 0xeb);
  }
  const u16 hole = m.w(lock);
  m.w(at::releaseVx, m.w(static_cast<u16>(hole + 0xa)));
  m.w(at::releaseVy, m.w(static_cast<u16>(hole + 0xc)));
  m.w(at::releaseX, static_cast<u16>(m.w(static_cast<u16>(hole + 0xe)) << 2));
  m.w(at::releaseY, static_cast<u16>(m.w(static_cast<u16>(hole + 0x10)) << 2));
  m.b(0x8f63, 0);
  u8 another = 0;
  for (u16 at = m.w(0x8990);; at = static_cast<u16>(at + 6)) {
    const u16 full = m.w(static_cast<u16>(at + 4));
    if (full == 0) continue;
    if (!negative(full)) break;  // past the last lock
    another = 0xff;
  }
  m.b(at::ballLocked, another);
  m.b(0x8f95, 0);
  m.b(at::ballHeld, 0xff);
  m.b(at::lockPending, 0xff);
  m.w(0x9211, m.w(0x9211) | 1);
  m.b(0x7c4a, m.b(0x7c4a) | 3);
  m.w(0x8f5f, 5);
}

void PdRules::newBall() {
  counting_ = 0;
  m.w(0x91c2, 0);
  m.b(0x8f90, 0);
  m.w(0x8f8e, 0);
  m.w(at::releaseVx, 0);
  m.w(at::releaseVy, 0);
  m.b(at::ballHeld, 0);
  m.b(0x8f64, 0);
  m.b(0x8f61, 0);
  if (m.b(0x8f62) == 0) {  // no ball is locked: the ball's own things go
    for (u16 lock = m.w(0x8990); !negative(m.w(lock)); lock = static_cast<u16>(lock + 6)) {  // pd:1bfb
      m.w(static_cast<u16>(lock + 4), 0);
      if (const u16 lamp = m.w(static_cast<u16>(lock + 2))) m.b(lamp, m.b(lamp) & 0xeb);
    }
    if (m.b(0x8f6f) == 0)  // the bonus, unless it is held
      for (u16 i = 0; i < 8; i += 2) m.w(static_cast<u16>(m.w(at::playerRecord) + at::bonus + i), 0);
    for (u16 flag : {0x8f73, 0x8f70, 0x8f6f, 0x8f63, 0x8f62}) m.b(flag, 0);
    for (u16 word : {0x8f58, 0x8f56, 0x8f74}) m.w(word, 0);
    m.b(0x8f71, 1);
  }
  m.w(at::eventTop, at::eventStack);
  m.w(0x9128, at::eventStack);
  m.w(at::lanesA, m.w(0x897a));
  m.w(at::lanesB, m.w(0x897e));
  m.w(at::hitRects, m.w(0x8976));
}

bool PdRules::touches(int x, int y) const {
  auto inside = [&](u16 r, int past) {
    return x >= m.w(r) && y >= m.w(static_cast<u16>(r + 2)) && x <= m.w(static_cast<u16>(r + 4)) - past && y <= m.w(static_cast<u16>(r + 6)) - past;
  };
  for (u16 r = m.w(at::hitRects); m.w(r) != kEnd; r = static_cast<u16>(r + 10))
    if (inside(r, 0)) return true;
  for (u16 list : {m.w(at::lanesA), m.w(at::lanesB)})
    for (u16 r = list; m.w(r) != kEnd; r = static_cast<u16>(r + 10))
      if (inside(r, 1)) return true;
  return false;
}

void PdRules::frame() {
  if (counting_ != 0) {
    if (wait_ == 0) {
      lamps();
      if (countdownStep()) wait_ = 0x1e + 0x28;
      return;
    }
    if (--wait_ != 0) return;
    // it is over: what is left of the object's turn, and of the frame
    if (const u16 message = m.w(static_cast<u16>(counting_ + 0x1a))) offerMessage(counting_, message);
    counting_ = 0;
    finishFrame();
    return;
  }
  auto hit = [&](auto&& look, bool marks) {
    m.w(0x9bf7, 0);
    m.w(0x9bf5, 0);
    look();
    if (m.w(0x9bf7) == 0) return;
    lightHit();
    if (marks) markHit();
    addHitScore();
  };
  updateTexts();
  objectTimers();
  display();
  hit([&] { hitRects(); }, true);
  hit([&] { lanes(m.w(at::lanesA), 2); }, false);
  hit([&] { lanes(m.w(at::lanesB), 6); }, false);
  hit([&] { if (m.b(at::mapEvent) != 0xff) mapEvent(m.b(at::mapEvent)); }, false);
  groupTick();
  runEvents();
  if (counting_ == 0) finishFrame();
}

void PdRules::finishFrame() {
  lamps();
  targetsDone();
  groupDone();
  clearTargets();
  blinkGroup();
  rotateLamps();
  standingTargets();
  holdBall();
  clearHits();
}

void PdRules::addBcd(u16 to, u16 from) {
  unsigned carry = 0;
  for (u16 i = 0; i < 6; ++i, ++to, ++from) m.b(to, bcdAdd(m.b(to), m.b(from), carry));
  m.w(0x654c, 0x348);  // how long before the idle texts
}

// --- the display

void PdRules::put(unsigned column, u8 c) {
  if (column < line_.size()) line_[column] = c;
}

void PdRules::showText(u16 text) {
  unsigned column = 0;
  for (u8 c = m.b(text); c != 0xff; c = m.b(++text)) put(column++, c);
  m.b(0x91c1, static_cast<u8>(column));
}

void PdRules::showNumber(u16 bcd, unsigned column, unsigned bytes) {
  u8 lead = 0;
  for (unsigned i = bytes; i-- > 0;) {
    const u8 two = m.b(static_cast<u16>(bcd + i)), high = two >> 4, low = two & 0x0f;
    lead |= high;
    put(column++, lead ? static_cast<u8>('0' + high) : ' ');
    lead |= low;
    put(column++, lead ? static_cast<u8>('0' + low) : ' ');
  }
  if (!(m.b(bcd) & 0x0f)) put(--column, '0');  // (a score of nought still shows one)
  m.b(0x91c1, static_cast<u8>(column));
}

/// The numbers in the texts that have them: player and ball, the jackpots, the hurry-up, the
/// bonus multiplier and Ignition's boosters.
void PdRules::updateTexts() {
  const u16 playerAndBall = m.w(0x896c);
  m.b(static_cast<u16>(playerAndBall + 8), static_cast<u8>(m.b(at::playerIndex) + '1'));
  m.b(static_cast<u16>(playerAndBall + 0x12), static_cast<u8>(3 - m.b(0x9be0) + '1'));
  auto digits = [&](u16 from, u16 text) {  // pd:3a17: four bytes, written from the text's last place back
    u16 to = static_cast<u16>(text + 0x13);
    for (u16 i = 0; i < 4; ++i) {
      const u8 two = m.b(static_cast<u16>(from + i));
      m.b(to--, static_cast<u8>('0' + (two & 0x0f)));
      m.b(to--, static_cast<u8>('0' + (two >> 4)));
    }
  };
  for (const u16 text : {m.w(0x896e), m.w(0x89a4), m.w(0x89a6)}) digits(0x651f, text);
  digits(0x652f, m.w(0x89a2));
  if (m.b(at::tableNumber) & 2) digits(0x651f, m.w(0x89a8));  // (tables 2 and 3 have a fourth: pd:39b1)
  unsigned times = m.b(0x8f71);  // DAA
  const bool carry = times > 0x99;
  if ((times & 0x0f) > 9) times += 6;
  if (carry || m.b(0x8f71) > 0x99) times += 0x60;
  times &= 0xff;
  const u16 bonusTimes = m.w(0x8970);
  m.b(static_cast<u16>(bonusTimes + 0x0b), static_cast<u8>('0' + (times & 0x0f)));
  m.b(static_cast<u16>(bonusTimes + 0x0a), times >> 4 ? static_cast<u8>('0' + (times >> 4)) : ' ');
  if (m.b(at::tableNumber) != 0) return;  // (the boosters are Ignition's)
  const u8 boosters = m.b(static_cast<u16>(m.w(at::playerRecord) + 0x10));
  m.b(0x6d09 + 5, static_cast<u8>('0' + (boosters >> 4)));
  m.b(0x6d09 + 6, static_cast<u8>('0' + (boosters & 0x0f)));
}

void PdRules::display() {
  if (m.w(0x8f8e) != 0) return;  // something of the rules has the display
  if (m.b(at::ballHeld) == 0) {  // a hurry-up counts up, and is shown over the lesser messages
    const u16 hurry = m.w(0x89a0);
    if (m.b(static_cast<u16>(hurry + 0x22)) & bit()) {
      if (m.b(at::tableNumber) == 3) {  // Nightmare's counts down, and ends below nought (pd:4272)
        unsigned borrow = 0;
        for (u16 i = 0; i < 6; ++i) m.b(0x652f + i, bcdSubtract(m.b(0x652f + i), m.b(0x6537 + i), borrow));
        if (m.b(0x6534) & 0x80) {
          m.b(0x876a, 0);
          m.b(static_cast<u16>(hurry + 0x22), m.b(static_cast<u16>(hurry + 0x22)) & static_cast<u8>(~bit()));
        }
      } else {
        addBcd(0x652f, 0x6537);
      }
      if (m.b(0x8f90) < 0x64) {
        m.w(0x91c2, 0);
        m.b(0x8f90, 0);
        showText(m.w(0x89a2));
        return;
      }
    }
  }
  if (const u16 running = m.w(0x91c2)) {
    if (!message(running, false)) {
      m.w(0x91c2, 0);
      m.b(0x8f90, 0);
    }
    return;
  }
  m.b(0x8f90, 0);
  const u16 texts = m.w(0x896a);
  bool idle = (m.w(0x654c) & 0x8000) != 0;
  if (!idle) {
    m.w(0x654c, static_cast<u16>(m.w(0x654c) - 1));
    if (m.w(0x654c) & 0x8000) {
      m.w(0x8f96, texts);
      idle = true;
    }
  }
  if (idle) {
    const u16 next = m.w(m.w(0x8f96));
    if (next != 0xffff) {
      if (!message(next, true)) m.w(0x8f96, static_cast<u16>(m.w(0x8f96) + 2));
      return;
    }
    m.w(0x8f96, texts);
    m.w(0x654c, 0x348);
  }
  for (u16 at = texts; !(m.w(at) & 0x8000); at = static_cast<u16>(at + 2)) m.b(static_cast<u16>(m.w(at) + 1), 0);
  m.b(0x6627 + 7, static_cast<u8>(m.b(at::playerIndex) + '1'));
  showText(0x6627);
  showNumber(m.w(at::playerRecord), 8, 6);
}

/// A message: its flags (1 scrolls in, 4 flashes, 8 ends at a short text, 10h counts up), how
/// often it flashes and how fast, its text and how long it lasts.
bool PdRules::message(u16 msg, bool starting) {
  m.b(0x8f9c, starting ? 0xff : 0);
  m.w(0x91ab, 0);
  u16 text = m.w(static_cast<u16>(msg + 4));
  if (m.b(static_cast<u16>(msg + 1)) == 0) {
    m.b(0x91c1, 0);
    m.b(0x8f9e, 1);
    m.b(0x8fa1, 0xff);
    m.b(0x8f9d, m.b(static_cast<u16>(msg + 3)));
    m.b(0x8fa0, m.b(static_cast<u16>(msg + 2)));
    m.w(0x8fa4, m.w(static_cast<u16>(msg + 6)));
    m.w(0x8fa2, 0);
    m.b(static_cast<u16>(msg + 1), 0xff);
    m.b(0x918a, 0x30);
  }
  m.w(0x91ab, 0x13);
  m.b(0x91c1, 0);
  const u8 flags = m.b(msg);
  auto over = [&] {  // pd:2eeb
    if (!starting) {
      m.w(0x91c2, 0);
      m.b(0x8fa1, 0);
      m.w(0x8f8e, 0);
    }
    return false;
  };
  auto less = [&](u16 where) {  // counted down: true at nought
    m.b(where, static_cast<u8>(m.b(where) - 1));
    return m.b(where) == 0;
  };
  if (flags & 0x01) {  // in from the right, a column every eight frames
    u16 column = static_cast<u16>(m.w(0x8fa2) >> 3);
    m.w(0x8fa2, static_cast<u16>(m.w(0x8fa2) + 1));
    m.w(0x91a3, static_cast<u16>(m.w(0x8fa4) + m.w(0x8fa2)));
    if (m.w(0x91a3) & 0x8000) return over();
    column = static_cast<u16>(column - 0x14);
    if (column & 0x8000) {
      column = static_cast<u16>(-column);
      m.w(0x91ab, static_cast<u16>(m.w(0x91ab) - column));
      if (m.w(0x91ab) & 0x8000) return true;
      m.b(0x91c1, static_cast<u8>(m.b(0x91c1) + column));
    } else {
      text = static_cast<u16>(text + column);
      if (m.b(text) == 0xff) return over();
    }
  }
  if (flags & 0x04) {  // flashing
    if (less(0x8f9e)) {
      m.b(0x8f9f, static_cast<u8>(~m.b(0x8f9f)));
      m.b(0x8f9e, m.b(0x8f9d));
      if (less(0x8fa0)) return over();
    }
    if (m.b(0x8f9f) != 0) text = 0x6659;
  }
  if ((flags & 0x08) && m.b(static_cast<u16>(text + 0x12)) == 0xff) return over();
  if (flags & 0x10) {  // counting up: each character climbs to its own
    u16 from = text;
    m.w(0x918b, from);
    text = 0x654e;
    if (m.b(0x918a) > 0x5a) {
      m.w(0x8fa4, static_cast<u16>(m.w(0x8fa4) - 1));
      if (m.w(0x8fa4) == 0) return over();
    } else if (less(0x8f9e)) {
      m.b(0x8f9e, m.b(0x8f9d));
      if (m.b(0x8f9e) == 0) return over();
      m.w(0x91a7, 0);
      const u8 reached = m.b(0x918a);
      u16 to = 0x654e;
      do {
        u8 c = m.b(m.w(0x918b));
        m.w(0x918b, static_cast<u16>(m.w(0x918b) + 1));
        if (reached <= c) {
          c = reached;
          m.w(0x91a7, 0xffff);
        }
        m.b(0x91a3, c);
        m.b(to++, c);
        m.w(0x91ab, static_cast<u16>(m.w(0x91ab) - 1));
      } while (m.w(0x91ab) != 0xffff);
      m.b(to, 0xff);
      m.b(0x918a, static_cast<u8>(m.b(0x918a) + 1));
      if (!(m.b(0x91a7) & 0x80)) {
        m.w(0x8fa4, static_cast<u16>(m.w(0x8fa4) - 1));
        if (m.w(0x8fa4) == 0) return over();
      }
    }
  }
  // as far as the columns left, or the text's end
  for (u8 c = m.b(text); c != 0xff; c = m.b(++text)) {
    put(m.b(0x91c1), c);
    m.b(0x91c1, static_cast<u8>(m.b(0x91c1) + 1));
    m.w(0x91ab, static_cast<u16>(m.w(0x91ab) - 1));
    if (m.w(0x91ab) == 0xffff) break;
  }
  return true;
}

void PdRules::objectTimers() {
  for (u16 list = m.w(0x8994);; list = static_cast<u16>(list + 2)) {
    const u16 di = m.w(list);
    if (negative(di)) return;
    if (m.w(static_cast<u16>(di + 0x26)) != 0) {
      m.w(static_cast<u16>(di + 0x26), static_cast<u16>(m.w(static_cast<u16>(di + 0x26)) - 1));
      if (m.w(static_cast<u16>(di + 0x26)) != 0) continue;
      m.b(static_cast<u16>(di + 0x22), m.b(static_cast<u16>(di + 0x22)) & static_cast<u8>(~bit()));
    }
    if (const u16 lamp = m.w(static_cast<u16>(di + 0x1e))) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
  }
}

// --- what the ball has hit

void PdRules::hitRects() {
  if (m.b(0x9bf4) != 0) return;
  if (m.b(0x9bfb) == 5) return;
  const u16 x = m.w(at::ballX), y = m.w(at::ballY);
  auto inside = [&](u16 r) { return x >= m.w(r) && y >= m.w(static_cast<u16>(r + 2)) && x <= m.w(static_cast<u16>(r + 4)) && y <= m.w(static_cast<u16>(r + 6)); };
  for (u16 rect = m.w(at::hitRects); m.w(rect) != kEnd; rect = static_cast<u16>(rect + 10)) {
    if (!inside(rect)) continue;
    const u16 group = m.w(static_cast<u16>(rect + 8));
    m.w(0x9bf5, group);
    const u16 sounds = m.w(static_cast<u16>(group + 2));
    if ((sounds >> 8) != 0xff) m.b(0x8769, static_cast<u8>(sounds >> 8));
    if ((sounds & 0xff) != 0xff) m.b(0x876a, static_cast<u8>(sounds));
    for (u16 target = m.w(group);;) {
      if (inside(static_cast<u16>(target + 6))) {
        if (m.b(static_cast<u16>(target + 1)) & bit()) break;
        m.w(0x9bf7, target);
        if (m.b(target) == 7 && m.w(static_cast<u16>(target + 0xe)) != 0) {
          m.w(0x9bf5, 0);
          m.w(0x9bf7, 0);
        }
        return;
      }
      target = m.w(static_cast<u16>(target + 4));
      if (target == 0) break;
    }
    break;
  }
  m.w(0x9bf7, 0);
  m.w(0x9bf5, 0);
}

void PdRules::lanes(u16 list, u8 sound) {
  const u16 x = m.w(at::ballX), y = m.w(at::ballY);
  for (u16 r = list; m.w(r) != kEnd; r = static_cast<u16>(r + 10)) {
    if (x < m.w(r) || y < m.w(static_cast<u16>(r + 2)) || x >= m.w(static_cast<u16>(r + 4)) || y >= m.w(static_cast<u16>(r + 6))) continue;
    if (m.b(0x8e93) != 0) return;  // tilted
    const u16 object = m.w(static_cast<u16>(r + 8));
    m.w(0x9bf7, object);
    m.w(0x9bf5, m.w(static_cast<u16>(object + 4)));
    m.b(0x9bf4, 0xff);
    m.b(0x8769, sound);
    return;
  }
}

void PdRules::lightHit() {
  const u16 target = m.w(0x9bf7);
  if (target == 0) return;
  if (const u16 lamp = m.w(static_cast<u16>(target + 2))) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) | bit());
}

void PdRules::markHit() {
  const u16 target = m.w(0x9bf7);
  if (target == 0) return;
  const u8 kind = m.b(target) & 0x7f;
  if (kind == 1 || kind == 8) m.b(static_cast<u16>(target + 1), m.b(static_cast<u16>(target + 1)) | bit());
  if (kind == 7) m.w(static_cast<u16>(target + 0xe), 0x14);
}

void PdRules::addHitScore() {
  u16 hit;
  if (m.w(0x8f65) != 0) {  // a hole that scores again and again
    m.w(0x8f67, static_cast<u16>(m.w(0x8f67) - 1));
    if (m.w(0x8f67) != 0) return;
    hit = m.w(0x8f69);
    m.w(0x8f67, m.w(0x8f65));
    m.w(0x8f6b, static_cast<u16>(m.w(0x8f6b) - 1));
    if (m.w(0x8f6b) == 0) {
      m.b(at::ballHeld, 0);
      m.w(0x8f65, 0);
      m.b(0x8769, 8);
      return;
    }
  } else {
    hit = m.w(0x9bf5);
    if (hit == 0) return;
  }
  const u16 player = m.w(at::playerRecord);
  addBcd(static_cast<u16>(player + at::bonus), static_cast<u16>(hit + 0xc));
  addBcd(player, static_cast<u16>(hit + 4));
}

void PdRules::mapEvent(u8 code) {
  m.b(at::mapEvent, 0xff);
  const u16 entry = static_cast<u16>(m.w(at::holes) + static_cast<u8>(code * 2));
  const u16 hole = m.w(entry);
  if (hole == 0) return;  // no line of the maps has such a number
  const u16 sounds = m.w(static_cast<u16>(m.w(static_cast<u16>(hole + 4)) + 2));
  if ((sounds >> 8) != 0xff) m.b(0x8769, static_cast<u8>(sounds >> 8));
  if ((sounds & 0xff) != 0xff) m.b(0x876a, static_cast<u8>(sounds));

  auto field = [&](u16 o) { return static_cast<u16>(hole + o); };
  if (m.b(field(1)) != 0) {
    m.b(field(1), 0);  // the ball coming out again
  } else if (const u8 kind = m.b(hole); kind == 6 || kind == 5) {
    bool begin = true;
    if (kind == 6) {  // a lock
      m.b(field(1), 0xff);
      m.b(0x8f64, 0xff);
      if (m.b(0x8f63) != 0) {
        for (u16 lock = m.w(0x8990); !negative(m.w(lock)); lock = static_cast<u16>(lock + 6)) {
          if (m.w(lock) != hole) continue;
          const u16 full = m.w(static_cast<u16>(lock + 4));
          if (full == 0) m.b(0x8f64, 0xff);
          if (negative(full)) {
            begin = false;
            break;
          }
          m.w(static_cast<u16>(lock + 4), 0xffff);
          m.b(0x8f62, 0xff);
          if (const u16 lamp = m.w(static_cast<u16>(lock + 2))) m.b(lamp, m.b(lamp) & 0xeb);
          break;
        }
      }
    } else {
      m.w(0x8f6b, m.w(field(8)));
      m.w(0x8f65, m.w(field(6)));
      m.w(0x8f67, 1);
    }
    if (begin) {
      m.b(at::ballHeld, 0xff);
      m.w(0x8f74, 0);
      m.w(0x9bf7, hole);
      const u16 object = m.w(field(4));
      m.w(0x8f69, object);
      m.w(0x9128, m.w(at::eventTop));
      if (object != 0) runEvent(object);
    }
    m.w(at::releaseVx, m.w(field(0xa)));
    m.w(at::releaseVy, m.w(field(0xc)));
    m.w(at::releaseX, static_cast<u16>(m.w(field(0xe)) << 2));
    m.w(at::releaseY, static_cast<u16>(m.w(field(0x10)) << 2));
  } else {
    m.w(0x9bf7, hole);
    const u16 object = m.w(field(4));
    if (m.b(hole) == 0x14 && object != 0) runEvent(object);
    m.w(0x9bf5, object);
  }
  // every other hole is ready again
  for (u16 list = m.w(at::holes); m.w(list) != kEnd; list = static_cast<u16>(list + 2))
    if (m.w(list) != hole) m.b(static_cast<u16>(m.w(list) + 1), 0);
}

// --- the event objects

void PdRules::groupTick() {
  if (m.b(0x8f72) == 0) return;
  u16 list = m.w(0x898c);
  for (;; list = static_cast<u16>(list + 2)) {
    const u16 entry = m.w(list);
    if (negative(entry)) return;
    const u16 lamp = m.w(static_cast<u16>(entry + 2));
    m.b(static_cast<u16>(lamp + 3), static_cast<u8>(~m.b(static_cast<u16>(lamp + 3))));
    if (m.b(static_cast<u16>(lamp + 1)) == 0) continue;
    if (m.b(lamp) & 2) runEvent(m.w(m.w(0x898e)));
    break;
  }
  for (list = m.w(0x898c); !negative(m.w(list)); list = static_cast<u16>(list + 2)) {
    const u16 lamp = m.w(static_cast<u16>(m.w(list) + 2));
    m.b(lamp, m.b(lamp) & 0xfd);
    m.b(static_cast<u16>(lamp + 3), 0);
  }
  m.b(0x8f72, 0);
}

void PdRules::offerMessage(u16 di, u16 message) {
  const u8 priority = m.b(static_cast<u16>(di + 2));
  if (priority < m.b(0x8f90)) return;
  m.b(0x8f90, priority);
  m.w(0x91c2, message);
  m.b(static_cast<u16>(message + 1), 0);
}

void PdRules::runEvents() {
  auto endRunning = [&] {  // pd:34cb
    m.b(0x8fa1, 0);
    m.w(0x8f8e, 0);
  };
  auto runRunning = [&] {  // pd:34b9
    const u16 di = m.w(0x8f8e);
    const u16 handler = m.w(static_cast<u16>(di + 0x16));
    if (handler == 0 || handle(handler, di)) endRunning();
  };
  if (m.w(0x8f8e) != 0) return runRunning();
  const u16 top = m.w(at::eventTop);
  if (top == at::eventStack) return;
  m.w(at::eventTop, static_cast<u16>(top - 4));
  u16 di = m.w(static_cast<u16>(top - 2));
  const bool arming = m.w(static_cast<u16>(top - 4)) != 0;
  auto field = [&](u16 o) { return static_cast<u16>(di + o); };
  auto sounds = [&](u16 word) {
    if ((word >> 8) != 0xff) m.b(0x8769, static_cast<u8>(word >> 8));
    if ((word & 0xff) != 0xff) m.b(0x876a, static_cast<u8>(word));
  };
  auto restart = [&] { m.w(field(0x26), m.w(field(0x24))); };

  if (arming) {
    sounds(m.w(field(0x1c)));
    if (const u16 lamp = m.w(field(0x1e)); lamp != 0 && m.b(field(1)) != 0xfe) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) | bit());
    if (const u16 message = m.w(field(0x20)); message != 0 && m.b(field(3)) >= m.b(0x8f90)) {
      m.b(0x8f90, m.b(field(3)));
      m.w(0x91c2, message);
      m.b(static_cast<u16>(message + 1), 0);
    }
    if (m.b(field(0x23)) & 4) restart();
    return;
  }

  const u16 player = m.w(at::playerRecord);
  addBcd(static_cast<u16>(player + at::bonus), field(0xe));  // pd:420f
  addBcd(player, field(6));
  sounds(m.w(field(4)));
  countObject(di);
  if (const u16 lamp = m.w(field(0x18))) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) | bit());
  if (const u16 lamp = m.w(field(0x1e))) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
  if (m.b(field(0x23)) & 1) {
    m.w(0x8f8e, di);
    return runRunning();
  }
  if (m.b(field(0x23)) & 2) restart();
  if (const u16 handler = m.w(field(0x16))) handle(handler, di);
  if (counting_ != 0) return;
  if (const u16 message = m.w(field(0x1a))) offerMessage(di, message);
}

void PdRules::countObject(u16& di) {
  const u16 player = m.w(at::playerRecord);
  auto field = [&](u16 o) { return static_cast<u16>(player + o); };
  auto count = [&](u16 o) {  // one more, in BCD
    unsigned carry = 0;
    m.b(field(o), bcdAdd(m.b(field(o)), 1, carry));
    m.b(field(static_cast<u16>(o + 1)), bcdAdd(m.b(field(static_cast<u16>(o + 1))), 0, carry));
  };
  if (di == m.w(0x8998)) {
    const u16 hits = m.w(field(0x16));
    if (hits >= 9) {
      di = pushEvent(m.w(0x899a));  // the program's own register is left there
      m.w(field(0x14), 0);
      m.w(field(0x16), 0);
      return;
    }
    m.w(field(0x16), static_cast<u16>(hits + 1));
    count(0x14);
  } else if (di == m.w(0x899c)) {
    m.w(field(0x12), static_cast<u16>(m.w(field(0x12)) + 1));
    count(0x10);
  }
}

void PdRules::runEvent(u16 object) {
  if (object == 0) return;
  if (const u16 di = m.w(static_cast<u16>(object + 0x14))) pushEvent(di);
}

u16 PdRules::pushEvent(u16 di) {
  m.w(0x919b, 0);
  m.w(0x91a3, 0);
  m.w(0x91af, 0);
  m.b(0x91af, bit());
  const u16 who = m.b(at::playerIndex);
  auto push = [&](u16 kind, u16 object) {
    const u16 top = m.w(at::eventTop);
    m.w(top, kind);
    m.w(static_cast<u16>(top + 2), object);
    m.w(at::eventTop, static_cast<u16>(top + 4));
  };
  auto arm = [&](u16 object) { m.b(static_cast<u16>(object + 0x22), m.b(static_cast<u16>(object + 0x22)) | bit()); };
  auto armed = [&](u16 object) { return (m.b(static_cast<u16>(object + 0x22)) & bit()) != 0; };
  auto disarm = [&](u16 object) {
    if (m.b(static_cast<u16>(object + 1)) != 0xfe) m.b(static_cast<u16>(object + 0x22), m.b(static_cast<u16>(object + 0x22)) & static_cast<u8>(~bit()));
  };

  if (m.b(di) == 0x2a) {  // a list of what to do, all at once
    for (di = static_cast<u16>(di + 2);;) {
      u16 what = m.w(di);
      di = static_cast<u16>(di + 2);
      if (what == kEnd) return di;
      if (what & 0x4000) {
        pushEvent(what & 0xbfff);
      } else if (what & 0x8000) {
        what &= 0x7fff;
        arm(what);
        if (what == m.w(0x89a0))
          for (u16 i = 0; i < 8; i += 2) m.w(static_cast<u16>(0x652f + i), m.w(static_cast<u16>(0x6527 + i)));
        push(0xffff, what);
      } else if (m.b(what) == 0x1f) {
        push(0, what);
      } else if (armed(what)) {
        disarm(what);
        push(0, what);
      }
    }
  }

  // a sequence: each player is at a step of it
  const u16 stepAt = static_cast<u16>(di + who + 2);
  auto entry = [&](u16 o) { return m.w(static_cast<u16>(di + static_cast<u8>(m.b(stepAt) << 1) + o)); };
  for (;;) {
    m.w(0x91a3, 0);
    m.b(0x91a3, static_cast<u8>(m.b(stepAt) << 1));
    u16 what = entry(0xa);
    if (what == kEnd) return di;
    if (what == 0xfffe) {
      m.b(stepAt, 0);
      continue;
    }
    if (what == 0xfffd) {
      m.b(stepAt, static_cast<u8>(m.b(stepAt) - 1));
      continue;
    }
    if (what == 0xfffc) {
      m.b(stepAt, static_cast<u8>(entry(0xc)));
      continue;
    }
    m.w(0x91a3, 0);
    if (m.b(di) != 0x29) m.b(stepAt, static_cast<u8>(m.b(stepAt) + 1));
    if (what & 0x4000) {
      pushEvent(what & 0xbfff);
    } else if (what & 0x8000) {
      what &= 0x7fff;
      m.w(0x91a3, 0xffff);
      arm(what);
      push(0xffff, what);
    } else if (m.b(what) == 0x1e) {
      if (!armed(what)) {
        m.b(stepAt, static_cast<u8>(m.b(stepAt) - 1));
      } else {
        disarm(what);
        push(0, what);
      }
    } else if (m.b(what) == 0x1f) {
      push(0, what);
    }
    return di;
  }
}

bool PdRules::handle(u16 handler, u16 di) {
  const u16 player = m.w(at::playerRecord);
  auto lit = [&](u16 o, u8 v) { m.b(o, static_cast<u8>(m.b(o) | v)); };
  auto words = [&](u16 from, u16 to) {
    for (u16 i = 0; i < 8; i += 2) m.w(static_cast<u16>(to + i), m.w(static_cast<u16>(from + i)));
  };
  const bool idle = m.b(0x8e8c) == 0;  // what several leave in the zero flag
  switch (handler) {
    case 0x3bfd: {  // the next step of a sequence, and of a row of lamps
      const u16 who = m.b(at::playerIndex);
      if (const u16 seq = m.w(static_cast<u16>(di + 0x28))) {
        const u16 stepAt = static_cast<u16>(seq + who + 2);
        m.b(stepAt, static_cast<u8>(m.b(stepAt) + 1));
        if (negative(m.w(static_cast<u16>(seq + m.b(stepAt) * 2 + 0xa)))) m.b(stepAt, static_cast<u8>(m.b(stepAt) - 1));
      }
      if (const u16 row = m.w(static_cast<u16>(di + 0x2a))) {
        for (u16 lamp = m.w(row); lamp != 0;) {
          if (m.b(static_cast<u16>(lamp + 1)) & bit()) {
            lamp = m.w(static_cast<u16>(lamp + 6));
            continue;
          }
          if (!(m.b(lamp) & 8)) lit(static_cast<u16>(lamp + 1), bit());
          break;
        }
      }
      if (const u16 word = m.w(static_cast<u16>(di + 0x2c))) m.w(word, m.w(static_cast<u16>(word + 2)));
      return false;
    }
    case 0x3c6a:  // an extra ball
      m.b(static_cast<u16>(m.w(0x8986) + 1), 0xff);
      m.b(0x8f6e, static_cast<u8>(m.b(0x8f6e) + 1));
      return false;
    case 0x3c76: case 0x3c77: case 0x3c78: case 0x3c79: case 0x3c7a: case 0x3da1: case 0x3da2: case 0x3da3:
      return false;
    case 0x3d02: case 0x3d08: case 0x3d0e: case 0x3d14: case 0x3d1a: case 0x3d20: case 0x3d26: case 0x3d2c: case 0x3d32:
      m.b(0x8f71, static_cast<u8>(2 + (handler - 0x3d02) / 6));  // the bonus multiplier
      return false;
    case 0x3d38:
      addBcd(player, 0x652f);
      return false;
    case 0x3da4:
      m.b(0x876a, 0x11);
      lit(0x3068 + 0x22, bit());
      m.b(0x303a + 0x22, m.b(0x303a + 0x22) & static_cast<u8>(~bit()));
      return false;
    case 0x3dbd:  // the score doubled
      words(player, 0x916a);
      addBcd(player, 0x916a);
      return false;
    case 0x3dd8:  // the bonus doubled
      words(static_cast<u16>(player + at::bonus), 0x916a);
      addBcd(static_cast<u16>(player + at::bonus), 0x916a);
      return false;
    case 0x3df5:  // hold the bonus
      m.b(0x8f6f, 0xff);
      return false;
    case 0x3dfb: {  // a message by how many of something have been hit
      const u16 which = static_cast<u16>((m.w(static_cast<u16>(player + 0x16)) - 1) << 1);
      const u16 message = m.w(static_cast<u16>(m.w(0x899e) + which));
      if (!negative(message)) offerMessage(di, message);
      return false;
    }
    case 0x3e16:  // the jackpot
      words(0x650f, 0x651f);
      addBcd(player, 0x650f);
      words(0x6517, 0x650f);
      return false;
    case 0x3e4d:
      addBcd(0x650f, 0x6507);
      words(0x650f, 0x651f);
      return false;
    case 0x3e71:
      return roulette();
    case 0x3f53:  // the bonus counted down into the score, while all else stands
      beginCountdown();
      counting_ = di;
      return false;
    case 0x4134:  // the locks lit
      if (m.b(0x8f62) != 0) return idle;
      m.b(0x8f63, 0xff);
      for (u16 lock = m.w(0x8990); !negative(m.w(lock)); lock = static_cast<u16>(lock + 6))
        if (const u16 lamp = m.w(static_cast<u16>(lock + 2))) {
          lit(lamp, 0x14);
          lit(static_cast<u16>(lamp + 1), bit());
        }
      return idle;
    case 0x4167:  // a ball locked
      if (m.b(0x8f63) != 0) {
        m.b(0x876a, 0xe);
        m.b(0x8f62, 0xff);
        m.w(0x8f5f, 4);
        m.b(at::ballHeld, 0xff);
        m.b(0x8f61, 0xff);
      }
      return idle;
    default: {
      char name[8];
      std::snprintf(name, sizeof name, "%04x", handler);
      throw DataError(std::string("PD.EXE: a handler not written yet, pd:") + name);
    }
  }
}

bool PdRules::roulette() {
  if (m.b(0x65e1) == 0) {  // begin: at a place by the clock
    m.b(0x65e1, 0xff);
    const u8 start = m.b(static_cast<u16>((m.w(at::clock) & 0x7f) + m.w(0x89b6)));
    m.w(0x65e2, static_cast<u16>(m.w(0x89b4) + start * 6));
    m.w(0x65e4, 2);
    m.w(0x65e6, 0xa);
    return m.b(0x6543) == 0;
  }
  const u16 first = m.w(0x89b4);
  for (u16 entry = first;; entry = static_cast<u16>(entry + 6)) {
    const u16 lamp = m.w(static_cast<u16>(entry + 2));
    if (negative(lamp)) break;
    if (lamp != 0) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
  }
  u16 di;
  for (;;) {
    di = m.w(0x65e2);
    const u16 lamp = m.w(static_cast<u16>(di + 2));
    if (negative(lamp)) {
      m.w(0x65e2, first);
      continue;
    }
    if (lamp != 0) m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) | bit());
    break;
  }
  showText(m.w(static_cast<u16>(di + 4)) ? m.w(static_cast<u16>(di + 4)) : 0x6adf);  // the prize's name
  m.w(0x65e4, static_cast<u16>(m.w(0x65e4) - 1));
  if (negative(m.w(0x65e4))) {
    m.w(0x65e6, static_cast<u16>(m.w(0x65e6) + 1));
    const u16 last = m.b(at::tableNumber) == 3 ? 0x40 : 0x32;
    if (!negative(static_cast<u16>(m.w(0x65e6) - last))) {  // it stops: the prize is given
      pushEvent(m.w(di));
      m.b(0x65e1, 0);
      return m.b(0x8e8c) == 0;
    }
    m.w(0x65e4, m.w(0x65e6) >> 2);
    di = static_cast<u16>(di + 6);
  }
  m.w(0x65e2, di);
  return m.b(0x6543) == 0;
}

// --- the countdown

void PdRules::beginCountdown() {
  m.w(0x8f76, 0x46);
  m.w(0x8f78, 0xf);
  m.w(0x8f74, 4);
  const u16 bonus = static_cast<u16>(m.w(at::playerRecord) + at::bonus);
  for (u16 i = 0; i < 8; i += 2) {
    m.w(static_cast<u16>(0x8f7a + i), m.w(static_cast<u16>(0x6544 + i)));  // what one step is worth
    m.w(static_cast<u16>(0x8f82 + i), m.w(static_cast<u16>(bonus + i)));   // what is left
  }
  showText(m.w(0x89b0));
  wait_ = 0;
}

bool PdRules::countdownStep() {
  showNumber(0x8f82, 10, 5);  // what is left
  m.w(0x8f76, static_cast<u16>(m.w(0x8f76) - 1));
  if (m.w(0x8f76) != 0) return false;
  m.w(0x8f76, m.w(0x8f74));
  // a digit at a time, the lowest first: as often as it says, a step off what is left and on
  // the score; then the step is ten times as much
  const u16 digit = static_cast<u16>(0xf - m.w(0x8f78));
  // (the program keeps where it is looking in these, and so do we, for the referee)
  m.w(0x9193, 0x8f7a);
  m.w(0x9197, 0x8f82);
  m.b(0x91a7, m.b(static_cast<u16>(0x8f82 + digit / 2)) & ((digit & 1) ? 0xf0 : 0x0f));
  if (m.b(0x91a7) != 0) {
    m.b(0x8769, 0x11);
    unsigned borrow = 0, carry = 0;
    for (u16 i = 0; i < 6; ++i) {
      const u16 left = static_cast<u16>(0x8f82 + i);
      m.b(left, bcdSubtract(m.b(left), m.b(static_cast<u16>(0x8f7a + i)), borrow));
    }
    m.w(0x9193, 0x8f80);
    for (u16 i = 0; i < 6; ++i) {
      const u16 score = static_cast<u16>(m.w(at::playerRecord) + at::score + i);
      m.b(score, bcdAdd(m.b(score), m.b(static_cast<u16>(0x8f7a + i)), carry));
    }
    return false;
  }
  m.w(0x8f78, static_cast<u16>(m.w(0x8f78) - 1));
  if (m.w(0x8f78) == 0) {
    showNumber(0x8f82, 10, 5);
    return true;
  }
  for (int bit = 0; bit < 4; ++bit) {
    unsigned carry = 0;
    for (u16 i = 0; i < 8; i += 2) {
      const u32 v = (static_cast<u32>(m.w(static_cast<u16>(0x8f7a + i))) << 1) | carry;
      m.w(static_cast<u16>(0x8f7a + i), static_cast<u16>(v));
      carry = v >> 16;
    }
  }
  for (u16 i = 0; i < 8; i += 2)
    if (m.w(static_cast<u16>(0x8f82 + i)) != 0) {
      m.w(0x8f76, m.w(0x8f74));
      return false;
    }
  return true;
}

// --- the lamps

void PdRules::lamps() {
  blinkLamps();
  updateLamps();
  lampChains();
  lampRows();
}

void PdRules::blinkLamps() {
  for (u16 list = m.w(0x8982);; list = static_cast<u16>(list + 2)) {
    const u16 group = m.w(list);
    if (negative(group)) return;
    u16 lamp = m.w(group);
    const u16 wait = static_cast<u16>(group + 0x16);
    bool counted = true;
    if (m.b(wait) == 0) {
      m.b(wait, m.b(static_cast<u16>(group + 0x17)));
      for (;;) {
        const u8 flags = m.b(lamp);
        if (m.b(0x8e8d) == 0 && !(flags & 4)) {
          counted = false;
          break;
        }
        if (flags & 0x40) {  // every one of the row turns over
          m.b(static_cast<u16>(lamp + 2), static_cast<u8>(~m.b(static_cast<u16>(lamp + 2))));
          if (const u16 next = m.w(static_cast<u16>(lamp + 6))) {
            lamp = next;
            continue;
          }
          break;
        }
        counted = false;
        if (flags & 0x20) {  // one after another
          const u16 phase = static_cast<u16>(group + 0x18);
          for (;;) {
            if (m.b(static_cast<u16>(lamp + 2)) != m.b(phase)) {
              m.b(static_cast<u16>(lamp + 2), m.b(phase));
              break;
            }
            lamp = m.w(static_cast<u16>(lamp + 6));
            if (lamp == 0) {
              m.b(phase, static_cast<u8>(~m.b(phase)));
              break;
            }
          }
        }
        break;
      }
    }
    if (counted) m.b(wait, static_cast<u8>(m.b(wait) - 1));
  }
}

void PdRules::lampColour(u16 lamp, u16 from) {
  const u16 three = static_cast<u16>(m.w(static_cast<u16>(lamp + 0x22)) * 3);
  for (u16 i = 0; i < 3; ++i) m.b(static_cast<u16>(at::lampColours + three + i), m.colours.at(static_cast<std::size_t>(three) + from + i));
}

void PdRules::updateLamps() {
  u16 shown = static_cast<u16>(m.w(at::playerRecord) + 0x18);
  u16 changes = 10;  // no more than this many colours change in a frame
  for (u16 list = m.w(0x8982);; list = static_cast<u16>(list + 2)) {
    const u16 group = m.w(list);
    if (negative(group)) return;
    for (u16 lamp = m.w(group); lamp != 0; lamp = m.w(static_cast<u16>(lamp + 6)), ++shown) {
      const u8 flags = m.b(lamp);
      u8 on;
      if (flags & 2) {
        on = m.b(static_cast<u16>(lamp + 3));
      } else {
        on = m.b(static_cast<u16>(lamp + 1)) & bit();
        const bool inverted = (flags & 0x10) != 0;
        if (!inverted || on != 0) {
          if (inverted) on ^= bit();
          if (m.b(0x8e8d) != 0 || (flags & 4)) on |= m.b(static_cast<u16>(lamp + 2));
        }
      }
      const bool want = on != 0 && m.b(0x8e93) == 0;
      if (want == (m.b(shown) != 0)) continue;
      m.b(shown, want ? 0xff : 0);
      if (const u16 record = m.w(static_cast<u16>(lamp + 4))) lampColour(record, m.w(want ? 0x8e9a : 0x8e98));
      if (--changes == 0) return;
    }
  }
}

void PdRules::lampChains() {
  if (m.b(at::tableNumber) != 0) return;  // Ignition's alone
  for (u16 list = m.w(0x8988);; list = static_cast<u16>(list + 2)) {
    const u16 chain = m.w(list);
    if (negative(chain)) return;
    if (m.w(chain) == 0) {
      m.w(chain, m.w(static_cast<u16>(chain + 2)));
      // the last of the row's lit lamps goes out
      u16 end = 0x6569;
      if (const u16 row = m.w(static_cast<u16>(chain + 4))) {
        for (u16 lamp = m.w(row);;) {
          if (!(m.b(static_cast<u16>(lamp + 1)) & bit())) break;
          m.w(end, lamp);
          end = static_cast<u16>(end + 2);
          lamp = m.w(static_cast<u16>(lamp + 6));
          if (lamp == 0) break;
        }
        const u16 last = m.w(static_cast<u16>(end - 2));
        if (last != 0 && (m.b(static_cast<u16>(last + 1)) & bit())) {
          m.b(static_cast<u16>(last + 1), m.b(static_cast<u16>(last + 1)) & static_cast<u8>(~bit()));
          if (const u16 sounds = m.w(static_cast<u16>(chain + 8))) {
            m.b(0x8769, static_cast<u8>(sounds >> 8));
            m.b(0x876a, static_cast<u8>(sounds));
          }
        }
      }
      if (const u16 seq = m.w(static_cast<u16>(chain + 6))) {
        const u16 stepAt = static_cast<u16>(seq + m.b(at::playerIndex) + 2);
        if (m.b(stepAt) != 0) m.b(stepAt, static_cast<u8>(m.b(stepAt) - 1));
      }
    }
    m.w(chain, static_cast<u16>(m.w(chain) - 1));
  }
}

void PdRules::lampRows() {
  for (u16 list = m.w(0x898a);; list = static_cast<u16>(list + 2)) {
    const u16 row = m.w(list);
    if (negative(row)) return;
    u16 lamp = m.w(row);
    while (lamp != 0 && (m.b(static_cast<u16>(lamp + 1)) & bit())) lamp = m.w(static_cast<u16>(lamp + 6));
    if (lamp == 0) continue;
    m.b(lamp, m.b(lamp) | 0x40);  // the next to be lit flashes, and those after it are out
    for (lamp = m.w(static_cast<u16>(lamp + 6)); lamp != 0; lamp = m.w(static_cast<u16>(lamp + 6))) {
      m.b(lamp, m.b(lamp) & 0xbf);
      m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
      m.b(static_cast<u16>(lamp + 2), 0);
    }
  }
}

// --- groups of targets

void PdRules::targetsDone() {
  if (m.w(0x8f8c) != 0) return;
  for (u16 rect = m.w(at::hitRects); m.w(rect) != kEnd; rect = static_cast<u16>(rect + 10)) {
    const u16 group = m.w(static_cast<u16>(rect + 8));
    // (an empty group is looked at all the same, at address 0, as the program does)
    u16 target = m.w(group);
    bool all = true;
    do {
      all = (m.b(static_cast<u16>(target + 1)) & bit()) != 0;
      if (all) target = m.w(static_cast<u16>(target + 4));
    } while (all && target != 0);
    if (!all) continue;
    m.w(0x8f8c, 0x28);
    m.w(0x8f8a, m.w(group));
    runEvent(group);
    return;
  }
}

void PdRules::groupDone() {
  if (m.w(0x8f56) != 0) return;
  for (u16 list = m.w(0x8982);; list = static_cast<u16>(list + 2)) {
    const u16 group = m.w(list);
    if (negative(group)) return;
    u16 lamp = m.w(group);
    bool all = true;
    do {
      all = !(m.b(lamp) & 8) && (m.b(static_cast<u16>(lamp + 1)) & bit()) != 0;
      if (all) lamp = m.w(static_cast<u16>(lamp + 6));
    } while (all && lamp != 0);
    if (!all) continue;
    m.w(0x8f56, 0x46);
    m.w(0x8f58, group);
    for (lamp = m.w(group);;) {
      m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(lamp + 1)) & static_cast<u8>(~bit()));
      m.b(lamp, m.b(lamp) & 0xfd);
      lamp = m.w(static_cast<u16>(lamp + 6));
      if (lamp == 0) break;
    }
    runEvent(group);
    return;
  }
}

void PdRules::clearTargets() {
  const u16 target = m.w(0x8f8a);
  if (target == 0) return;
  m.w(0x8f8c, static_cast<u16>(m.w(0x8f8c) - 1));
  if (m.w(0x8f8c) != 0) return;
  m.b(static_cast<u16>(target + 1), m.b(static_cast<u16>(target + 1)) & static_cast<u8>(~bit()));
  m.w(0x8f8a, m.w(static_cast<u16>(target + 4)));
  if (m.w(0x8f8a) != 0) m.w(0x8f8c, 1);
}

void PdRules::blinkGroup() {
  const u16 group = m.w(0x8f58);
  if (group == 0) return;
  m.w(0x8f56, static_cast<u16>(m.w(0x8f56) - 1));
  if (m.w(0x8f56) == 0) {
    for (u16 lamp = m.w(group);;) {
      m.b(lamp, m.b(lamp) & 0xfd);
      lamp = m.w(static_cast<u16>(lamp + 6));
      if (lamp == 0) break;
    }
    m.w(0x8f58, 0);
    return;
  }
  u8 on = (m.w(0x8f56) & 4) ? 0 : 0xff;
  for (u16 lamp = m.w(group);;) {
    m.b(static_cast<u16>(lamp + 3), on);
    m.b(lamp, m.b(lamp) | 2);
    on = static_cast<u8>(~on);
    lamp = m.w(static_cast<u16>(lamp + 6));
    if (lamp == 0) break;
  }
}

void PdRules::rotateLamps() {
  if (m.b(0x8f93) != 0) {
    for (u16 list = m.w(0x8984); !negative(m.w(list)); list = static_cast<u16>(list + 2)) {
      u16 lamp = m.w(m.w(list));
      const u8 first = m.b(static_cast<u16>(lamp + 1));
      for (;;) {
        const u16 next = m.w(static_cast<u16>(lamp + 6));
        if (next == 0) break;
        m.b(static_cast<u16>(lamp + 1), m.b(static_cast<u16>(next + 1)));
        lamp = next;
      }
      m.b(static_cast<u16>(lamp + 1), first);
    }
  }
  m.b(0x8f93, 0);
}

void PdRules::standingTargets() {
  for (u16 rect = m.w(at::hitRects);; rect = static_cast<u16>(rect + 10)) {
    const u16 group = m.w(static_cast<u16>(rect + 8));
    if (negative(group)) return;
    for (u16 target = m.w(group); target != 0 && m.b(target) == 7; target = m.w(static_cast<u16>(target + 4)))
      if (const u16 wait = m.w(static_cast<u16>(target + 0xe))) m.w(static_cast<u16>(target + 0xe), static_cast<u16>(wait - 1));
  }
}

void PdRules::holdBall() {
  if (m.b(0x8f64) != 0) {
    if (m.w(0x91c2) != 0) {
      m.b(at::ballHeld, 0xff);
    } else if (m.w(at::eventTop) != m.w(0x9128)) {
      m.b(0x8f64, 0xff);
      m.b(at::ballHeld, 0xff);
    } else if (m.b(0x8f61) != 0) {
      m.b(at::ballHeld, 0xff);
    } else {
      m.b(0x8769, 8);
      m.b(at::ballHeld, 0);
      m.b(0x8f64, 0);
    }
  } else if (m.b(0x8f61) != 0) {
    m.b(at::ballHeld, 0xff);
  }
}

void PdRules::clearHits() {
  if (m.b(at::ballHeld) != 0) return;
  m.w(0x9bf5, 0);
  m.w(0x9bf7, 0);
  m.w(at::ballX, 0);
  m.w(at::ballY, 0);
  m.b(0x9bf4, 0);
}

}  // namespace encore::dreams
