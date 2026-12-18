// (see PdPhysics.h)
#include "engine/dreams/PdPhysics.h"

#include <algorithm>

namespace encore::dreams {
namespace {

constexpr u16 kKeys = 0x9b91;  ///< a bit a key, held
// The ball: a place is 24 bits, in 1024ths of a dot, and its middle word is in quarters.
constexpr u16 kX = 0x9c26, kXQuarters = 0x9c27, kY = 0x9c29, kYQuarters = 0x9c2a;
constexpr u16 kVx = 0x9c2e, kVy = 0x9c30, kGravityX = 0x9c0f, kGravity = 0x9c11;
// The flippers: speed, angle, the picture wanted and the one drawn.
constexpr u16 kLeft = 0x9bff, kRight = 0x9c07, kAngle = 2, kWanted = 4, kDrawn = 5;
constexpr u16 kShapes = 0x9bba, kMirror = 0x9c22;
// A step's walk.
constexpr u16 kStepX = 0x9c43, kStepY = 0x9c44, kSignX = 0x9c45, kSignY = 0x9c46, kLeftToGo = 0x9c47, kError = 0x9c48;
// A hit.
constexpr u16 kSurface = 0x9c3b, kHitAngle = 0x9c3c, kNearX = 0x9c37, kNearY = 0x9c39, kTried = 0x9c3d;
constexpr u16 kMapFlags = 0x9c13;
constexpr u16 kParams = 0x9be2, kSurfaceVx = 0x9bec, kSurfaceVy = 0x9bee, kNudgePush = 0x9bf0, kKick = 0x9bf2;
constexpr u16 kKicked = 0x9bf4, kKickScore = 0x9bf5, kKickObject = 0x9bf7, kTablePush = 0x9bf9;

/// Speeds are kept within this either way (pd:26b5).
constexpr u16 kFastest = 0x0fa0;

/// A speed with a third byte for its sign, as the program adds to it.
struct Wide {
  u16 low;
  u8 high;
};
Wide wide(u16 v) { return {v, static_cast<u8>((v & 0x8000) ? 0xff : 0)}; }
void add(Wide& s, u16 v) {
  const u32 sum = static_cast<u32>(s.low) + v;
  s.low = static_cast<u16>(sum);
  s.high = static_cast<u8>(s.high + ((v & 0x8000) ? 0xff : 0) + (sum >> 16));
}
void subtract(Wide& s, u16 v) {
  const int borrow = s.low < v;
  s.low = static_cast<u16>(s.low - v);
  s.high = static_cast<u8>(s.high - ((v & 0x8000) ? 0xff : 0) - borrow);
}
u16 clamped(const Wide& s) {
  if (!(s.high & 0x80)) {
    const int borrow = s.low > kFastest;
    return (static_cast<u8>(0 - s.high - borrow) & 0x80) ? kFastest : s.low;
  }
  const int carry = static_cast<u32>(s.low) + kFastest > 0xffff;
  return (static_cast<u8>(s.high + carry) & 0x80) ? static_cast<u16>(-kFastest) : s.low;
}
/// A quarter of it, but never nothing of something (pd:2694).
Wide quartered(u16 v) {
  u16 q = static_cast<u16>(static_cast<i16>(v) >> 2);
  if (q == 0 && (v & 3)) q = static_cast<u16>(q + 1);
  return wide(q);
}

/// The low word of a product (pd:2657), and the same of two signed words (pd:2668).
u16 times(u16 a, u16 b) { return static_cast<u16>(static_cast<u32>(a) * b); }
u16 timesSigned(u16 a, u16 b) {
  const bool negative = ((a ^ b) & 0x8000) != 0;
  if (a & 0x8000) a = static_cast<u16>(-a);
  if (b & 0x8000) b = static_cast<u16>(-b);
  const u16 p = times(a, b);
  return negative ? static_cast<u16>(-p) : p;
}

/// `v` times a sine: bits 15 to 30 of the product, the sine's sign in the top of `sign`. A
/// factor of 1 stands for a whole one (pd:261a).
u16 turn(u16 v, u16 factor, u8 sign) {
  u16 cx = factor, bx = 0;
  if (cx == 1) {
    cx = static_cast<u16>(v << 1);
  } else {
    if (v & 0x8000) {
      v = static_cast<u16>(-v);
      sign = static_cast<u8>(~sign);
    }
    for (int i = 0; i < 16; ++i) {
      const int carry = bx >> 15;
      bx = static_cast<u16>(bx << 1);
      const bool take = (cx & 0x8000) != 0;
      cx = static_cast<u16>((cx << 1) | carry);
      if (take) {
        if (static_cast<u32>(bx) + v > 0xffff) cx = static_cast<u16>(cx + 1);
        bx = static_cast<u16>(bx + v);
      }
    }
    cx = static_cast<u16>((cx << 1) | (bx >> 15));
  }
  return (sign & 0x80) ? static_cast<u16>(-cx) : cx;
}

bool negativeDifference(u16 a, u16 b) { return (static_cast<u16>(a - b) & 0x8000) != 0; }

}  // namespace

void PdPhysics::load(ByteView segment, ByteView lower, ByteView upper) {
  maps_.fill(0);
  std::copy(segment.begin(), segment.end(), maps_.begin());
  std::copy(lower.begin(), lower.end(), maps_.begin() + kLowerMap);
  std::copy(upper.begin(), upper.end(), maps_.begin() + kUpperMap);
}

void PdPhysics::setup(int table) {
  // pd:07a9, pd:0901, pd:0a59 and pd:0bb7: the flippers' pictures' places, the mirror, how far down the
  // table they are, and the list of shape heights
  static constexpr struct { u16 pictures, mirror, down, heights; } kTables[4] = {
      {0x7ccc, 0x121, 0x4c, 0x80bf}, {0x7d30, 0x129, 0x4f, 0x80e1}, {0x7d30, 0x127, 0x4e, 0x80e1},
      {0x7d30, 0x129, 0x4f, 0x80e1}};
  const auto& t = kTables[table];
  w(0x7cca, t.pictures);
  w(kMirror, t.mirror);
  w(0x9c24, t.down);
  // pd:0cfd: each shape's place, from the table's list of heights
  u16 heights = t.heights;
  for (u16 shape = w(0x80af); w(shape) != 0; shape = static_cast<u16>(shape + w(shape)), heights = static_cast<u16>(heights + 2)) {
    w(static_cast<u16>(shape + 2), w(0x9c24));
    w(static_cast<u16>(shape + 4), w(heights));
  }
  // pd:1dba: each picture's shape, for a flipper to be looked for in
  u16 shape = w(0x80af);
  for (u16 i = 0; i < 0x11; ++i, shape = static_cast<u16>(shape + w(shape))) w(static_cast<u16>(kShapes + 2 * i), static_cast<u16>(shape + 2));
  indexMap(w(0x80b3));
}

// --- the maps -------------------------------------------------------------------------------

void PdPhysics::indexMap(u16 map_) {
  u16 bx = map_, di = 0;
  // a run of dots: up to the byte with its top bit set, or none for a lone ff
  const auto run = [&]() -> u8 {
    if (map(bx) == 0xff) {
      ++bx;
      return 0;
    }
    u8 n = 0;
    do {
      ++n;
    } while (!(map(bx++) & 0x80));
    return n;
  };
  while (di < 0x800) {
    u8 n = run();
    bx = static_cast<u16>(bx + n);
    maps_[di] = static_cast<u8>(bx);
    maps_[static_cast<u16>(di + 1)] = static_cast<u8>(bx >> 8);
    maps_[static_cast<u16>(di + 2)] = n;
    di = static_cast<u16>(di + 3);
    bx = static_cast<u16>(bx + n);
    n = run();
    maps_[di++] = n;
    bx = static_cast<u16>(bx + 2 * n);
  }
}

bool PdPhysics::mapAt(Pos p, u8& surface_, u8& angle) const {
  u16 at_ = static_cast<u16>(p.y * 4);
  const u16 row = static_cast<u16>(map(at_) | (map(static_cast<u16>(at_ + 1)) << 8));
  const u8 first = map(static_cast<u16>(at_ + 2));
  u16 bx = row;
  u8 count = first;
  if (p.x & 0x100) {  // the right of the table: after the left's dots, angles and surfaces
    count = map(static_cast<u16>(at_ + 3));
    const u8 skip = first ? first : u8{1};
    bx = static_cast<u16>(row + skip + 2 * count);
  }
  if (count == 0) return false;
  u8 left = count;
  while (map(bx++) != static_cast<u8>(p.x))
    if (--left == 0) return false;
  const u16 back = static_cast<u16>(0xff00 | static_cast<u8>(0 - count));
  bx = static_cast<u16>(bx - 1 + back);
  angle = map(bx);
  bx = static_cast<u16>(bx + back);
  surface_ = map(bx) & 0x7f;
  return true;
}

u8 PdPhysics::mapCode(u8 code) {
  switch (code) {
    case 0xfc: w(kGravity, 0x11); return 0xff;
    case 0xfb: w(kGravity, 9); return 0xff;
    case 0xfe:  // up onto the ramps
    case 0xfd: {
      const bool upper = code == 0xfe;
      w(at::lanesA, w(upper ? 0x897c : 0x897a));
      w(at::lanesB, w(upper ? 0x8980 : 0x897e));
      w(at::hitRects, w(upper ? 0x8978 : 0x8976));
      indexMap(w(upper ? 0x80b7 : 0x80b3));
      b(0x7c4b, upper ? 0xc0 : 0x80);
      return 0xff;
    }
    default: return code;
  }
}

/// A dot of kind f: a one-way line, which is a wall from its shut side, or a numbered line.
bool PdPhysics::special(u8 code, u8 angle) {
  const u8 kind = b(kSurface) & 0xf0;
  if (kind == 0) {
    if (!(b(kMapFlags) & 1)) return false;
    b(kSurface, 6);
    u8 way = b(kSignX), across = angle;
    if (code & 1) {
      across = static_cast<u8>(across - 0x40);
      way = b(kSignY);
    }
    if (!((way ^ across) & 0x80)) return true;
    b(kMapFlags, b(kMapFlags) & 0xfe);
    return false;
  }
  if (kind == 0x10 && (b(kMapFlags) & 2)) {
    const u8 event = mapCode(angle);
    b(kMapFlags, b(kMapFlags) & 0xfd);
    b(at::mapEvent, event);
  }
  return false;
}

// --- the flippers' shapes -------------------------------------------------------------------
// A shape, from its x: +0 x, +2 y, +4 width, +5 flags, +6 rows, +8 a word a row from the
// second on (where its columns start), the columns from +8 + 2 * rows, and their angles.

bool PdPhysics::inShape(u16 shape, Pos p, u8& angle) const {
  const u16 across = static_cast<u16>(p.x - w(shape));
  if (across & 0xff00) return false;
  const u8 dx = static_cast<u8>(across);
  const u16 y0 = w(static_cast<u16>(shape + 2)), dy = static_cast<u16>(p.y - y0);
  if (dy & 0x8000) {
    if (p.y < y0) return false;
    angle = 0;  // (far below: taken as inside)
    return true;
  }
  if (b(static_cast<u16>(shape + 4)) < dx) return false;
  const u16 rows = w(static_cast<u16>(shape + 6));
  if (dy >= rows) return false;
  const u16 from = dy ? w(static_cast<u16>(shape + 6 + 2 * dy)) : 0;
  const u16 length = static_cast<u16>(w(static_cast<u16>(shape + 8 + 2 * dy)) - from - 1);
  if (length & 0xff00) return false;
  const u16 row = static_cast<u16>(shape + 8 + 2 * rows + from);
  if (dx < b(row) || b(static_cast<u16>(row + (length & 0xff))) < dx) return false;
  const u8 count = static_cast<u8>(length + 1);
  u8 best = 0xff, bestLeft = 0, left = count;
  u16 bx = row;
  do {
    int d = b(bx++) - dx;
    if (d < 0) d = -d;
    if (static_cast<u8>(d) < best) best = static_cast<u8>(d), bestLeft = left;
  } while (--left != 0);
  bx = static_cast<u16>(bx - bestLeft);
  angle = b(static_cast<u16>(bx + w(static_cast<u16>(shape + 6 + 2 * rows))));
  return true;
}

/// The drawn picture stepped to the wanted one, the ball pushed out of the flipper at each.
void PdPhysics::sweep(u16 flipper_, Pos& p) {
  w(kNearX, 0);
  const u16 wanted = static_cast<u16>(flipper_ + kWanted), drawn = static_cast<u16>(flipper_ + kDrawn);
  while (b(wanted) != b(drawn)) {
    const u8 next = static_cast<u8>(b(drawn) + (b(wanted) < b(drawn) ? 0xff : 1));
    b(drawn, next);
    const u16 shape = w(static_cast<u16>(kShapes + static_cast<u8>(next * 2)));
    u8 angle = 0;
    while (inShape(shape, p, angle)) {
      b(kNearX + 1, angle);
      const u8 t = static_cast<u8>(angle - 0x20);
      const u16 by = static_cast<u16>((t & 0x80) ? 1 : 0xffff);
      if (t & 0x40)
        p.y = static_cast<u16>(p.y + by);
      else
        p.x = static_cast<u16>(p.x + by);
      b(kNearX, 1);
    }
  }
}

/// The ball's next dot against a flipper's edge: only a shape's listed columns. The left's
/// shape serves the right, looked at from the other side.
bool PdPhysics::edge(int which, Pos p, u8& angle) {
  const u8 frame = b(static_cast<u16>((which == 0 ? kLeft : kRight) + kDrawn));
  const u16 shape = w(static_cast<u16>(kShapes + 2 * frame));
  u16 x = p.x;
  if (which == 1) {
    if (w(kMirror) < p.x) return false;
    x = static_cast<u16>(w(kMirror) - p.x);
  }
  const u16 across = static_cast<u16>(x - w(shape));
  const u16 dy = static_cast<u16>(p.y - w(static_cast<u16>(shape + 2)));
  bool met = false;
  u8 dx = static_cast<u8>(across);
  u8 flags = 0;
  if (!(across & 0xff00) && !(dy & 0x8000) && b(static_cast<u16>(shape + 4)) >= dx && dy < w(static_cast<u16>(shape + 6))) {
    flags = b(static_cast<u16>(shape + 5));
    b(kSurface, flags);
    if (flags & 0x80) {  // the whole box, met straight up or down
      b(kSurface, flags & 0x3f);
      angle = static_cast<u8>(((flags & 0x40) << 1) | 0x40);
      return true;
    }
    const u16 rows = w(static_cast<u16>(shape + 6));
    const u16 from = dy ? w(static_cast<u16>(shape + 6 + 2 * dy)) : 0;
    const u16 length = static_cast<u16>(w(static_cast<u16>(shape + 8 + 2 * dy)) - from - 1);
    if (!(length & 0xff00)) {
      u16 bx = static_cast<u16>(shape + 8 + 2 * rows + from);
      u8 left = static_cast<u8>(length + 1);
      do {
        if (b(bx) == dx) {
          const u8 a = b(static_cast<u16>(bx + w(static_cast<u16>(shape + 6 + 2 * rows))));
          b(kSurface, which == 0 ? 1 : 2);
          angle = which == 0 ? a : static_cast<u8>(-a);
          met = true;
          break;
        }
        ++bx;
      } while (--left != 0);
    }
  }
  return met;
}

// --- the walk -------------------------------------------------------------------------------

PdPhysics::Met PdPhysics::collide(Pos& p, u8 code, u8& mask) {
  Pos next = p;
  b(kTried, 0);
  const u8 sign = b((code & 1) ? kSignY : kSignX);
  const u16 step_ = static_cast<u16>(static_cast<i16>(static_cast<i8>(sign)));
  const u8 half = static_cast<u8>(static_cast<i8>(sign) >> 1);
  u16& along = (code & 1) ? next.y : next.x;
  along = static_cast<u16>((code & 2) ? along - step_ : along + step_);
  u8 way = static_cast<u8>((code & 2) ? static_cast<u8>(~half) + 2 : half + 2);
  if (code & 1) way = static_cast<u8>((way << 2) | (way >> 6));  // a bit of its own for each way
  b(kHitAngle, way);
  if (way & mask) return Met::Blocked;
  w(kNearX, next.x);
  w(kNearY, next.y);

  const auto hit = [&](u8 angle) {
    mask |= b(kHitAngle);
    b(kHitAngle, angle);
    return Met::Hit;
  };
  u8 angle = 0;
  for (int which = 0; which < 2; ++which) {
    if (edge(which, next, angle)) return hit(angle);
    if (which == 1 && w(kMirror) < next.x) continue;  // (not counted: left of it altogether)
    b(kTried, static_cast<u8>(b(kTried) + 1));
  }
  u8 surface_ = 0;
  if ((next.y >> 8) < 2 && mapAt(next, surface_, angle)) {
    b(kSurface, surface_);
    if ((surface_ & 0x0f) != 0x0f || special(code, angle)) return hit(angle);
  } else {
    b(kMapFlags, 0xff);
  }
  p = next;
  return Met::Free;
}

u8 PdPhysics::stepSize() {
  b(kError, 0);
  const auto axis = [&](u16 place, u16 speed, u16 count, u16 sign) -> u8 {
    const u16 a = static_cast<u16>((w(place) & 0x3ff) + w(speed));
    i8 whole = static_cast<i8>(static_cast<i8>(a >> 8) >> 2);
    u8 s = 1;
    if (whole < 0) whole = static_cast<i8>(-whole), s = 0xff;
    b(count, static_cast<u8>(whole));
    b(sign, s);
    return static_cast<u8>(whole);
  };
  const u8 x = axis(kX, kVx, kStepX, kSignX);
  return static_cast<u8>(x + axis(kY, kVy, kStepY, kSignY));
}

/// The hit point, the bounce, and how much of the step is left after it.
void PdPhysics::respond(Pos p, u8 code, u8& count) {
  w(at::ballX, p.x);
  w(at::ballY, p.y);
  if ((b(kSurface) & 0x0f) >= 8) return;
  // (every surface's routine in the table at 803b is pd:28a6)
  bounce(code);
  const u8 steps = stepSize();
  count = std::min(b(kLeftToGo), steps);
  b(kLeftToGo, count);
}

void PdPhysics::step() {
  if (b(at::ballHeld)) return;
  w(kKickScore, 0);
  b(kKicked, 0);
  w(kKickObject, 0);
  u8 steps = stepSize();
  Pos p{static_cast<u16>(static_cast<i16>(w(kXQuarters)) >> 2), static_cast<u16>(static_cast<i16>(w(kYQuarters)) >> 2)};

  // the flippers, swept against the ball: the right one is the left one mirrored
  u8 side = 0, angle = 0;
  sweep(kLeft, p);
  if (b(kNearX)) {
    side = 1;
    angle = b(kNearX + 1);
  } else if (w(kMirror) < p.x) {
    b(kRight + kDrawn, b(kRight + kWanted));
  } else {
    Pos mirrored{static_cast<u16>(w(kMirror) - p.x), p.y};
    sweep(kRight, mirrored);
    p = {static_cast<u16>(w(kMirror) - mirrored.x), mirrored.y};
    if (b(kNearX)) {
      side = 2;
      angle = static_cast<u8>(-b(kNearX + 1));
    }
  }

  u8 count = steps, mask = 0;
  if (side) {  // a flipper swept into the ball
    w(kSurface, static_cast<u16>(side | (angle << 8)));
    b(kTried, 0);
    b(kLeftToGo, count);
    respond(p, 1, count);
    count = b(kLeftToGo);
  } else if (count) {
    b(kLeftToGo, count);
  }

  while (count) {
    // which way next: the one that keeps nearest the line
    int a = static_cast<i8>(b(kError) + b(kStepX));
    int c = static_cast<i8>(b(kError) - b(kStepY));
    const u8 aa = static_cast<u8>(a < 0 ? -a : a), cc = static_cast<u8>(c < 0 ? -c : c);
    u8 code = cc < aa ? 0 : 1;
    mask &= 0x7f;
    Met met = collide(p, code, mask);
    if (met == Met::Hit) {
      respond(p, code, count);
      count = b(kLeftToGo);
      continue;
    }
    if (met == Met::Blocked) {
      // hit that way already: the other way, then both together, then the other way back
      const Pos from = p;
      code ^= 1;
      bool diagonal = false;
      if (collide(p, code, mask) == Met::Free) {
        code ^= 1;
        u8 none = 0;
        if (collide(p, code, none) == Met::Free) diagonal = true, mask = none;
        else code ^= 1;
      }
      if (!diagonal) {
        code ^= 6;
        if (!b((code & 1) ? kStepY : kStepX)) {
          p = from;
          if (collide(p, code, mask) == Met::Free) {
            code ^= 3;
            u8 none = 0;
            if (collide(p, code, none) == Met::Free) diagonal = true, mask = none;
            else code ^= 3;
          }
        }
      }
      if (!diagonal) {  // stuck: this axis is given up for the rest of the step
        p = from;
        b(kError, 0);
        b((code & 1) ? kStepX : kStepY, 0);
        const u8 rest = b((code & 1) ? kStepY : kStepX);
        count = std::min(b(kLeftToGo), rest);
        b(kLeftToGo, count);
        continue;
      }
      // (pd:23af: the diagonal's other dot, by the error's own second bit)
      const u8 by = b((code & 1) ? kStepY : kStepX);
      b(kError, static_cast<u8>((b(kError) & 2) ? b(kError) - by : b(kError) + by));
    }
    // a dot gone
    b(kError, static_cast<u8>((code & 1) ? b(kError) + b(kStepX) : b(kError) - b(kStepY)));
    mask = 0;
    count = static_cast<u8>(b(kLeftToGo) - 1);
    b(kLeftToGo, count);
  }

  // where it got to, with the fraction the speed leaves
  const auto settle = [&](u16 place, u16 quarters, u16 speed, u16 dot) {
    w(place, static_cast<u16>(w(place) + w(speed)));
    w(quarters, static_cast<u16>((dot << 2) | (b(quarters) & 3)));
  };
  settle(kX, kXQuarters, kVx, p.x);
  settle(kY, kYQuarters, kVy, p.y);
  flippersAndGravity();
}

// --- the bounce -----------------------------------------------------------------------------

u16 PdPhysics::sine(u8 angle) const {
  if (angle & 0x40) {
    angle = static_cast<u8>(-(angle & 0x3f));
    if (angle == 0) return 1;
  }
  const std::size_t at_ = w(0x80bb) + 2u * (angle & 0x3f);
  return static_cast<u16>(m.colours[at_] | (m.colours[at_ + 1] << 8));
}

u16 PdPhysics::divide(u16 bx, u16 dx, u8 shift) {
  if (bx & 0x8000) bx = static_cast<u16>(-bx);
  if (!(dx & 0x8000)) dx = static_cast<u16>(-dx);
  u8 high = 0;
  for (; shift; --shift) {
    high = static_cast<u8>((high << 1) | (bx >> 15));
    bx = static_cast<u16>(bx << 1);
  }
  int carry = bx >> 15;
  u16 cx = static_cast<u16>(bx << 1);
  bx = high;
  for (u8 n = 0x10; n; --n) {
    b(0x9c49, n);
    bx = static_cast<u16>((bx << 1) | carry);
    const int fits = static_cast<u32>(bx) + dx > 0xffff;
    if (fits) bx = static_cast<u16>(bx + dx);
    const int out = cx >> 15;
    cx = static_cast<u16>((cx << 1) | fits);
    carry = out;
  }
  return cx;
}

u16 PdPhysics::divideSigned(u16 bx, u16 dx, u8 shift) {
  const u16 q = divide(bx, dx, shift);
  return ((dx ^ bx) & 0x8000) ? static_cast<u16>(-q) : q;
}

/// The surface's five numbers; a kicker's score, or a flipper's own speed where it was met.
void PdPhysics::surface() {
  w(kSurfaceVx, 0);
  w(kSurfaceVy, 0);
  const u8 s = b(kSurface);
  b(0x9bfb, s);
  const u8 kind = s & 0x0f;
  const u16 record = static_cast<u16>(0x804b + 10 * (kind ? kind - 1 : 0));
  for (int i = 0; i < 5; ++i) w(static_cast<u16>(kParams + 2 * i), w(static_cast<u16>(record + 2 * i)));
  if (s == 1) {
    const u16 dx = static_cast<u16>(w(at::ballX) - w(0x8091)), speed = w(kLeft);
    if (dx & 0x8000) return;
    w(kSurfaceVy, static_cast<u16>(-timesSigned(speed, dx)));
    w(kSurfaceVx, timesSigned(speed, static_cast<u16>(w(at::ballY) - w(0x8093))));
  } else if (s == 2) {
    const u16 dx = static_cast<u16>(w(at::ballX) - w(0x8095)), speed = w(kRight);
    if (!(dx & 0x8000)) return;
    w(kSurfaceVy, timesSigned(speed, dx));
    w(kSurfaceVx, static_cast<u16>(-timesSigned(speed, static_cast<u16>(w(at::ballY) - w(0x8097)))));
  } else if ((s & 0xf0) == 0x10 || (s & 0xf0) == 0x20) {
    const u16 kicker = (s & 0xf0) == 0x10 ? 0x8099 : 0x80a4;
    if (b(0x8e93)) return;  // tilted
    b(kKicked, 0xff);
    w(kKickObject, kicker);
    const u8 offset = b(static_cast<u16>(kicker + 1));
    w(kKickScore, offset ? static_cast<u16>(kicker + offset) : 0);
  }
}

/// The speed turned into the surface's frame, what is across it sent back and damped, the
/// push of flipper, nudge and kicker, and turned back.
void PdPhysics::bounce(u8 code) {
  // the fraction put to the edge of the dot it came from
  const u16 place = (code & 1) ? kY : kX;
  const u8 sign = b((code & 1) ? kSignY : kSignX);
  w(place, static_cast<u16>((w(place) & 0xfc00) | static_cast<u8>(~(static_cast<i8>(sign) >> 1))));
  surface();

  const u8 a = static_cast<u8>(static_cast<u8>(~b(kHitAngle)) + 0x40), a90 = static_cast<u8>(a + 0x40);
  const u16 cosine = sine(a90), sin_ = sine(a);
  w(kNearX, cosine);
  b(kNearY, a90);
  w(kTried, sin_);
  b(0x9c3f, a);

  Wide vx = wide(w(kVx)), vy = wide(w(kVy));
  add(vx, w(kSurfaceVx));
  add(vy, w(kSurfaceVy));
  add(vy, w(kNudgePush));
  const u16 x = clamped(vx), y = clamped(vy);

  const u16 along = static_cast<u16>(turn(x, sin_, a) + turn(y, cosine, a90));
  u16 across = static_cast<u16>(turn(y, sin_, a) - turn(x, cosine, a90));
  if (!(across & 0x8000)) {  // going away from it already
    w(kKickScore, 0);
    b(kKicked, 0);
    w(kKickObject, 0);
    return;
  }
  w(0x9c41, along);
  const u16 slant = divide(along, across, 4);
  // too shallow a slant, or too soft a touch, does not bounce at all
  if (!negativeDifference(slant, w(kParams + 8)) || !negativeDifference(across, w(kParams + 6))) across = 0;

  w(kKick, 0);
  u16 kick = 0;
  if (across != 0 && b(kKicked) != 0) {
    kick = 0xe4a8;
    if ((b(kSurface) & 0x0f) == 3) kick = negativeDifference(0xfc18, across) ? 0 : 0xf63c;
  }
  if (kick) {
    w(kKick, kick);
    // (the first kind of kicker is taken for the round bumpers, the second for the slings)
    ((b(kSurface) & 0xf0) == 0x10 ? felt.bumper : felt.sling) = true;
  } else {
    w(kKickScore, 0);
    b(kKicked, 0);
    w(kKickObject, 0);
  }

  u16 out = static_cast<u16>(across + w(kKick));
  const bool negative = (out & 0x8000) != 0;
  if (negative) out = static_cast<u16>(-out);
  out = static_cast<u16>(out - divide(out, w(kParams + 4), 8));
  if (negative) out = static_cast<u16>(-out);

  u16 grip = w(kParams), give = w(kParams + 2);
  if (!negativeDifference(out, 0xfc01)) {  // a soft one: both grow
    const u16 more = static_cast<u16>((static_cast<u16>(-out) >> 6) + 1);
    grip = times(grip, more);
    give = times(give, more);
  }
  const u16 slip = static_cast<u16>(w(kTablePush) + w(kNudgePush) - w(0x9c41));
  w(kTablePush, static_cast<u16>(w(kTablePush) - divideSigned(slip, give, 8)));
  const u16 new_ = divideSigned(static_cast<u16>(w(0x9c41) + divideSigned(slip, grip, 8)), 0x801, 0x0b);

  const u16 backX = static_cast<u16>(turn(new_, sin_, a) + turn(out, cosine, a90));
  const u16 backY = static_cast<u16>(turn(new_, cosine, a90) - turn(out, sin_, a));
  Wide ny = quartered(backY);
  subtract(ny, w(kSurfaceVy));
  subtract(ny, w(kNudgePush));
  w(kVy, clamped(ny));
  Wide nx = quartered(backX);
  subtract(nx, w(kSurfaceVx));
  const u16 last = clamped(nx);
  w(kVx, last ? last : u16{1});
}

// --- the flippers, gravity and the picture ---------------------------------------------------

void PdPhysics::flipper(u16 at_, bool pressed) {
  u8 c;
  if (pressed) {
    if (!b(kLeft + kDrawn) && !b(kRight + kDrawn)) {
      b(0x8769, 3);  // the flipper's sound
      b(0x8f93, b(0x8f93) | 0x80);
    }
    c = static_cast<u8>(b(at_) - 8);
    if (static_cast<u8>(c + 0x64) & 0x80) c = 0x9c;
  } else {
    c = static_cast<u8>(b(at_) + 6);
  }
  const u16 speed = static_cast<u16>(static_cast<i16>(static_cast<i8>(c)));
  w(at_, speed);
  const u16 angle = static_cast<u16>(at_ + kAngle);
  w(angle, static_cast<u16>(w(angle) - speed));
  u16 q = static_cast<u16>(divideSigned(w(angle), 0x37, 0) - 1);
  if (q & 0x8000) {
    q = 0;
    w(angle, 0x37);
    w(at_, 0);
  } else if (++q >= 0x10) {
    q = 0x10;
    w(angle, 0x370);
    w(at_, 0);
  }
  b(static_cast<u16>(at_ + kWanted), static_cast<u8>(q));
}

void PdPhysics::sprite(u16 frame, u16 object) {
  const u16 dots = static_cast<u16>(0xa820 + (frame << 8) + ((frame << 8) >> 1));
  if (w(static_cast<u16>(object + 0x7c56)) == dots) return;
  w(static_cast<u16>(object + 0x7c56), dots);
  b(static_cast<u16>(object + 0x7c4a), b(static_cast<u16>(object + 0x7c4a)) | 2);
  const u16 record = static_cast<u16>(w(0x7cca) + frame * 10);
  for (u16 i = 0; i < 8; i += 2) w(static_cast<u16>(object + 0x7c4c + i), w(static_cast<u16>(record + 2 + i)));
}

void PdPhysics::flipperPictures() {
  w(0x9c05, w(0x9c01));
  w(0x9c0d, w(0x9c09));
  sprite(static_cast<u16>(b(kLeft + kDrawn) >> 2), 0x20);
  sprite(static_cast<u16>((b(kRight + kDrawn) >> 2) + 5), 0x40);
}

void PdPhysics::flippersAndGravity() {
  const bool off = b(0x8f95) == 0xff;
  flipper(kLeft, !off && (b(kKeys + 5) & 0x04));
  flipper(kRight, !off && (b(kKeys + 6) & 0x40));
  flipperPictures();
  w(kVx, static_cast<u16>(w(kVx) + w(kGravityX)));
  w(kVy, static_cast<u16>(w(kVy) + w(kGravity)));
  u16 push = w(kTablePush);  // the table settles
  if (push & 0x8000)
    ++push;
  else if (push)
    --push;
  w(kTablePush, push);
}

// --- a frame ---------------------------------------------------------------------------------

void PdPhysics::frame() {
  if (b(kKeys + 3) & 0x02) w(0x8f5f, 8);  // pause
  for (int i = 0; i < 3; ++i) step();
  picture();
}

void PdPhysics::picture() {
  // the ball's picture: its place and speed as 32 bits, eight times over
  constexpr u16 object = 0x9211;
  const auto longAt = [&](u16 at_) { return static_cast<u32>(w(at_) | (static_cast<u32>(w(static_cast<u16>(at_ + 2))) << 16)); };
  const auto put = [&](u16 to, u16 place, u16 quarters, u16 sprite) {
    w(to, static_cast<u16>(w(place) << 3));
    w(static_cast<u16>(to + 2), static_cast<u16>(static_cast<i16>(w(quarters)) >> 5));
    const u32 v = longAt(to) - 0xe000;
    w(to, static_cast<u16>(v));
    w(static_cast<u16>(to + 2), static_cast<u16>(v >> 16));
    w(sprite, static_cast<u16>(v >> 13));
  };
  put(object + 2, kX, kXQuarters, 0x7c4c);
  put(object + 6, kY, kYQuarters, 0x7c4e);
  b(0x7c4a, b(0x7c4a) | 2);
  w(object + 0x12, static_cast<u16>(w(kVx) << 3));
  w(object + 0x14, static_cast<u16>(static_cast<i8>(b(kVx + 1)) >> 5));
  w(object + 0x16, static_cast<u16>(w(kVy) << 3));
  w(object + 0x18, static_cast<u16>(static_cast<i8>(b(kVy + 1)) >> 5));
  if (static_cast<i16>(w(object + 8)) >= 0x40) b(0x8f94, 0xff);  // drained
}

void PdPhysics::nudge() {
  const u8 count = static_cast<u8>(b(0x9bfc) - 1);
  b(0x9bfc, count);
  if (count & 0x80) {  // every so often, the nudges are counted up
    b(0x9bfc, 0x46);
    const bool tooMany = static_cast<i8>(b(0x9bfd)) > 3;
    b(0x9bfd, 0);
    if (tooMany) {
      w(0x8f5f, 9);  // tilt
      return;
    }
  }
  if (b(0x9c36) == 0) {
    if (!(b(kKeys + 7) & 0x02)) {
      b(0x9bfe, 0);
    } else if (b(0x9bfe) == 0) {
      w(at::clock, 0);
      b(0x9bfe, 0xff);
      b(0x9c36, 1);
      felt.nudge = true;
      w(kNudgePush, 0x320);
      b(0x9bfd, static_cast<u8>(b(0x9bfd) + 1));
    }
    return;
  }
  if (b(0x9c36) == 1) {
    if (static_cast<i16>(w(at::clock)) < 4) return;
    b(0x9c36, 2);
    w(at::clock, 0);
    w(kNudgePush, 0xff06);
  }
  if (b(0x9c36) == 2) {
    if (static_cast<i16>(w(at::clock)) < 2) return;
    b(0x9c36, 0);
    w(at::clock, 0);
    w(kNudgePush, 0);
  }
}

void PdPhysics::plunger() {
  constexpr u16 rod = 0x9237, ball = 0x9211, drawn = 0x9c2c;
  const auto sprite = [&](u16 at_) {
    const u32 v = static_cast<u32>(w(at_) | (static_cast<u32>(w(static_cast<u16>(at_ + 2))) << 16));
    return static_cast<u16>(v >> 13);
  };
  if (b(kKeys + 10) & 0x01) {
    if (static_cast<i16>(w(drawn)) < 0x20) {
      const u32 sum = static_cast<u32>(w(rod + 6)) + 0x1000;
      w(rod + 6, static_cast<u16>(sum));
      b(rod + 8, static_cast<u8>(b(rod + 8) + (sum >> 16)));
      w(drawn, static_cast<u16>(w(drawn) + 1));
    }
  } else {
    u16 pull = w(drawn);
    w(drawn, 0);
    if (pull == 0) return;
    b(0x8769, 7);  // the plunger's sound
    pull = static_cast<u16>(pull << 4);
    const int borrow = w(rod + 7) < pull;
    w(rod + 7, static_cast<u16>(w(rod + 7) - pull));
    b(rod + 9, static_cast<u8>(b(rod + 9) - borrow));
    // and the ball goes, if it is down the lane
    if (static_cast<i16>(w(ball + 4)) >= static_cast<i16>(w(0x91b8) - 1) && static_cast<i16>(w(ball + 8)) >= static_cast<i16>(w(0x91bc))) {
      w(kVy, static_cast<u16>(w(kVy) - static_cast<u16>(pull << 3)));
      felt.launch = static_cast<u8>(std::min<u16>(pull >> 4, 32));
    }
  }
  w(0x7cae, sprite(rod + 6));
  w(0x7cac, sprite(rod + 2));
  b(0x7caa, b(0x7caa) | 3);
}

}  // namespace encore::dreams
