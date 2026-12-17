// (see DreamsSpike.h)
#include "engine/dreams/DreamsSpike.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <cstdlib>
#include <utility>
#include <vector>

#include "core/Error.h"
#include "core/File.h"
#include "engine/table/Engine.h"

namespace encore {
namespace {

constexpr int kWidth = 320, kDreamsRows = 512, kRows = 576, kPitch = kWidth / 8;
/// Dreams' table stands at the bottom of this one, so that the drain is where the engine's is.
constexpr int kTop = kRows - kDreamsRows;
/// Dreams' collision map marks where the ball's middle may not go. This engine tests a ring of
/// this radius round the ball, so the walls are what is this far from anywhere the middle can be.
constexpr int kRadius = 8;
constexpr u8 kShut = 2;  ///< a dot the fill from the open is not to pass

/// PD.EXE: the header's size, and the segment the tables' palettes are in.
constexpr std::size_t kHeader = 1024, kPaletteSegment = 0x70c * 16, kTitlePalette = 0x2e50;

/// PD.EXE's sound segment (pd:CODE:1c0d), and where its lists are in it, each a word for each
/// table: pointers to the jingles' places at 3ae, the effects' samples at 4ba7 and the tunes'
/// places at 3a2 (from its third word), the main tunes a byte each at 3ba, and the effects'
/// period at 4baf.
constexpr std::size_t kSoundSegment = 0x1c0d * 16, kJingleList = 0x3ae, kEffectList = 0x4ba7, kTuneList = 0x3a2 + 2 * 2,
                      kMainTune = 0x3ba, kEffectPeriod = 0x4baf, kSoundSize = 0x4c00;
/// PDTIT.VGA: 320 by 200, a byte a dot, with 240 colours in PD.EXE (pd:496f). Ignition's banner is
/// its first rows.
constexpr int kTitleWidth = 320, kTitleRows = 200, kBannerRows = 44, kBannerStep = 45, kTitleColours = 240;

/// And the ball's picture: for each of the video card's four planes a count of rows, then each
/// row as a skip, a count and that many bytes, every one a dot four along from the last.
constexpr std::size_t kBallShape = 0x12724;
constexpr int kBallSize = 15;

BallSprite readBall(ByteView exe) {
  BallSprite ball;
  ball.width = ball.height = kBallSize;
  ball.pixels.assign(kBallSize * kBallSize, 0);
  ball.opaque.assign(kBallSize * kBallSize, 0);
  std::size_t at = kBallShape;
  const auto next = [&] {
    if (at >= exe.size()) throw DataError("PD.EXE is too short");
    return exe[at++];
  };
  for (int plane = 0; plane < 4; ++plane) {
    const int rows = next();
    if (rows != kBallSize) throw DataError("PD.EXE's ball is not where it should be");
    for (int y = 0; y < rows; ++y) {
      const int skip = next(), count = next();
      for (int i = 0; i < count; ++i) {
        const int x = (skip + i) * 4 + plane;
        const u8 colour = next();
        if (x >= kBallSize) throw DataError("PD.EXE's ball is not where it should be");
        ball.pixels[static_cast<std::size_t>(y * kBallSize + x)] = colour;
        ball.opaque[static_cast<std::size_t>(y * kBallSize + x)] = 1;
      }
    }
  }
  return ball;
}
constexpr int kFrames = 5, kLevel = 2;  ///< a flipper's pictures, and the one that lies level
/// How far a flipper swings to either side of level, in radians.
constexpr float kSwing = 25.5f * 3.14159265f / 180.0f;

/// What differs between the tables' playfields. Places are in Dreams' dots.
struct Layout {
  const char* ext;            ///< the picture's and maps' extension
  std::size_t palette;        ///< in the palettes' segment (the word at 91bf its set-up writes)
  int colours;                ///< 64 and the word at 8e96
  std::size_t flipperPlaces;  ///< in the file: the places of the flippers' pictures (the word at 7cca)
  int pivotX[2], pivotY;      ///< what each turns about (the middle of the round end of the level picture)
  struct Line { int x0, y0, x1, y1; };
  std::array<Line, 2> feet;   ///< across the foot of each inlane rail
  struct Spot { int x, y; };
  std::array<Spot, 2> open;   ///< in the open, and in the plunger's lane
  std::vector<Spot> ramps;    ///< inside each ramp
  std::vector<Spot> bumpers;  ///< their middles
  std::array<int, 4> slings;  ///< the left one's left and right, the right one's left and right
  int slingTop, slingBottom;
  /// Rails whose two lines in the map are a ball's width apart: widening the walls by the ball
  /// leaves nothing of them, so each is put in down its middle, two dots thick.
  std::vector<Line> thin;
  /// A ramp's level top, where this engine's ball comes to a stop: between these it is rolled
  /// on, to the right. Nothing where right is nought.
  struct { int left, right, bottom; } crest;
};

const Layout& layoutOf(int table) {
  static const Layout layouts[2] = {
      {"IGN", 0x1ea8, 125, 0x1265c, {89, 200}, 460, {{{89, 445, 75, 466}, {200, 445, 214, 466}}}, {{{145, 300}, {308, 400}}},
       {}, {{123, 133}, {182, 182}}, {62, 85, 214, 238}, 359, 416, {}, {0, 0, 0}},
      {"STW", 0x20d6, 110, 0x126c0, {92, 204}, 471, {{{98, 460, 87, 482}, {198, 460, 209, 482}}}, {{{145, 300}, {305, 400}}},
       {{37, 165}, {160, 185}, {32, 385}, {264, 385}}, {{195, 133}, {258, 133}, {232, 186}}, {43, 76, 222, 254}, 358, 431, {{21, 371, 21, 420}, {274, 371, 274, 420}}, {110, 200, 22}},
  };
  if (table < 0 || table > 1) throw DataError("that Dreams table is not ported");
  return layouts[table];
}

/// The map's surface codes.
namespace surface {
constexpr u8 oneWay = 15, sensor = 31;  ///< lines the ball crosses, the one-way ones only one way
constexpr u8 bumper = 23, slingshot = 35;
}  // namespace surface

Bytes need(const std::filesystem::path& path) {
  auto bytes = file::readAll(path);
  if (!bytes) throw DataError("cannot read " + path.string());
  return std::move(*bytes);
}

/// TBLDETLO: for each of 512 rows, the left 256 dots then the rest, each either ff or a list of
/// surface codes (the last with its top bit set), then as many angles, then as many places.
/// Gives the code at each dot, 0 where there is none, and in `angles` each one's angle (256 a
/// turn).
Bytes readMap(const Bytes& d, Bytes& angles) {
  Bytes out(static_cast<std::size_t>(kWidth) * kDreamsRows, 0);
  angles = out;
  std::size_t at = 0;
  auto next = [&]() -> u8 {
    if (at >= d.size()) throw DataError("the collision map ends too soon");
    return d[at++];
  };
  for (int y = 0; y < kDreamsRows; ++y)
    for (int half = 0; half < 2; ++half) {
      u8 v = next();
      if (v == 0xff) continue;
      std::vector<u8> codes{static_cast<u8>(v & 0x7f)};
      while (!(v & 0x80)) {
        v = next();
        codes.push_back(static_cast<u8>(v & 0x7f));
      }
      std::vector<u8> turned(codes.size());
      for (u8& a : turned) a = next();
      for (std::size_t i = 0; i < codes.size(); ++i) {
        const int x = next() + half * 256;
        if (x >= kWidth) continue;
        out[static_cast<std::size_t>(y) * kWidth + x] = codes[i];
        angles[static_cast<std::size_t>(y) * kWidth + x] = turned[i];
      }
    }
  return out;
}

/// Each run of one-way dots as a line from end to end. A dot of angle a shuts to a ball
/// moving towards a less a quarter turn (pd:CODE map_special: a step along x is stopped by the
/// angle's top bit, one along y by that of the angle less 40h).
std::vector<DreamsSpike::Gate> readGates(const Bytes& map, const Bytes& angles) {
  std::vector<DreamsSpike::Gate> gates;
  std::vector<u8> taken(map.size(), 0);
  for (std::size_t from = 0; from < map.size(); ++from) {
    if (map[from] != surface::oneWay || taken[from]) continue;
    std::vector<std::size_t> run{from};
    taken[from] = 1;
    for (std::size_t k = 0; k < run.size(); ++k) {
      const int x = static_cast<int>(run[k]) % kWidth, y = static_cast<int>(run[k]) / kWidth;
      for (int ny = y - 1; ny <= y + 1; ++ny)
        for (int nx = x - 1; nx <= x + 1; ++nx) {
          if (nx < 0 || ny < 0 || nx >= kWidth || ny >= kDreamsRows) continue;
          const std::size_t p = static_cast<std::size_t>(ny) * kWidth + nx;
          if (map[p] == surface::oneWay && !taken[p]) taken[p] = 1, run.push_back(p);
        }
    }
    // its ends: the two dots furthest apart
    int ax = 0, ay = 0, bx = 0, by = 0, most = -1;
    for (const std::size_t p : run)
      for (const std::size_t q : run) {
        const int px = static_cast<int>(p) % kWidth, py = static_cast<int>(p) / kWidth;
        const int qx = static_cast<int>(q) % kWidth, qy = static_cast<int>(q) / kWidth;
        if (const int d = (px - qx) * (px - qx) + (py - qy) * (py - qy); d > most) most = d, ax = px, ay = py, bx = qx, by = qy;
      }
    const float turn = static_cast<float>(static_cast<u8>(angles[from] - 0x40)) * 6.2831853f / 256.0f;
    const float nx = std::cos(turn), ny = std::sin(turn);
    gates.push_back({static_cast<float>(ax), static_cast<float>(ay + kTop), static_cast<float>(bx), static_cast<float>(by + kTop), nx, ny});
  }
  return gates;
}

bool stops(u8 code) { return code != 0 && code != surface::oneWay && code != surface::sensor; }

/// The sensor lines' angles that change the ball's level (pd:CODE:1e02).
constexpr u8 kGoUp = 0xfe, kGoDown = 0xfd;
/// And the pull: 9 as at a new ball, or 11h on the way up a ramp (pd:CODE:2176, 21d9).
constexpr u8 kPullEased = 0xfb, kPullSteep = 0xfc;
constexpr int kPull = 9, kPullUp = 0x11;

/// Each line of a map's that changes the level, as a box round it.
std::vector<std::array<int, 4>> levelLines(const Bytes& map, const Bytes& angles, u8 which) {
  std::vector<std::array<int, 4>> boxes;
  std::vector<u8> taken(map.size(), 0);
  auto is = [&](std::size_t p) { return map[p] == surface::sensor && angles[p] == which; };
  for (std::size_t from = 0; from < map.size(); ++from) {
    if (!is(from) || taken[from]) continue;
    std::vector<std::size_t> run{from};
    taken[from] = 1;
    std::array<int, 4> box{kWidth, kDreamsRows, 0, 0};
    for (std::size_t k = 0; k < run.size(); ++k) {
      const int x = static_cast<int>(run[k]) % kWidth, y = static_cast<int>(run[k]) / kWidth;
      box = {std::min(box[0], x), std::min(box[1], y), std::max(box[2], x), std::max(box[3], y)};
      for (int ny = y - 2; ny <= y + 2; ++ny)
        for (int nx = x - 2; nx <= x + 2; ++nx) {
          if (nx < 0 || ny < 0 || nx >= kWidth || ny >= kDreamsRows) continue;
          const std::size_t p = static_cast<std::size_t>(ny) * kWidth + nx;
          if (is(p) && !taken[p]) taken[p] = 1, run.push_back(p);
        }
    }
    boxes.push_back(box);
  }
  return boxes;
}

/// From dots shut to the fill and places in the open: where the ball's middle can get to,
/// widened by the ball, and so what is left solid (a mask of the engine's).
Bytes solidAround(std::vector<u8>& open, const Bytes& map, const std::vector<std::pair<int, int>>& seeds) {
  std::vector<std::pair<int, int>> queue;
  auto visit = [&](int x, int y) {
    if (x < 0 || y < 0 || x >= kWidth || y >= kDreamsRows) return;
    const std::size_t p = static_cast<std::size_t>(y) * kWidth + x;
    if (open[p] || stops(map[p])) return;
    open[p] = 1;
    queue.emplace_back(x, y);
  };
  for (const auto& [x, y] : seeds) visit(x, y);
  while (!queue.empty()) {
    const auto [x, y] = queue.back();
    queue.pop_back();
    visit(x - 1, y), visit(x + 1, y), visit(x, y - 1), visit(x, y + 1);
  }
  std::vector<u8> clear(static_cast<std::size_t>(kWidth) * kRows, 0);
  for (int y = 0; y < kDreamsRows; ++y)
    for (int x = 0; x < kWidth; ++x) {
      if (open[static_cast<std::size_t>(y) * kWidth + x] != 1) continue;
      for (int dy = -kRadius; dy <= kRadius; ++dy)
        for (int dx = -kRadius; dx <= kRadius; ++dx) {
          const int cx = x + dx, cy = y + kTop + dy;
          if (dx * dx + dy * dy <= kRadius * kRadius && cx >= 0 && cy >= 0 && cx < kWidth && cy < kRows)
            clear[static_cast<std::size_t>(cy) * kWidth + cx] = 1;
        }
    }
    return clear;
}

void set(Bytes& mask, int x, int y) { mask[static_cast<std::size_t>(y) * kPitch + (x >> 3)] |= static_cast<u8>(0x80 >> (x & 7)); }

/// A record of a list of boxes (zoneRec): the box alone is changed.
void box(Engine& e, u16 record, int x0, int y0, int x1, int y1) {
  e.nativeW(static_cast<u16>(record + zoneRec::xMin)) = static_cast<u16>(x0);
  e.nativeW(static_cast<u16>(record + zoneRec::yMin)) = static_cast<u16>(y0);
  e.nativeW(static_cast<u16>(record + zoneRec::xMax)) = static_cast<u16>(x1);
  e.nativeW(static_cast<u16>(record + zoneRec::yMax)) = static_cast<u16>(y1);
}

}  // namespace

DreamsSpike DreamsSpike::load(const std::filesystem::path& dir, int table) {
  const Layout& layout = layoutOf(table);
  Bytes angles;
  const std::string ext = layout.ext;
  const Bytes exe = need(dir / "PD.EXE"), art = need(dir / ("TABLE2M." + ext)), map = readMap(need(dir / ("TBLDETLO." + ext)), angles);
  if (art.size() != static_cast<std::size_t>(kWidth) * kDreamsRows) throw DataError("TABLE2M." + ext + " is not a table's picture");
  if (exe.size() < kHeader + kPaletteSegment + layout.palette + static_cast<std::size_t>(layout.colours) * 3)
    throw DataError("PD.EXE is too short");

  DreamsSpike s;
  s.table_ = table;
  s.picture_.assign(static_cast<std::size_t>(kWidth) * kRows, 0);
  std::copy(art.begin(), art.end(), s.picture_.begin() + static_cast<std::ptrdiff_t>(kTop) * kWidth);
  // As PD.EXE loads it (pd:CODE:2959): the table's colours, black up to 128, and the first 64
  // twice more.
  const u8* from = exe.data() + kHeader + kPaletteSegment + layout.palette;
  std::copy_n(from, layout.colours * 3, s.palette_.begin());
  std::copy_n(from, 64 * 3, s.palette_.begin() + 128 * 3);
  std::copy_n(from, 64 * 3, s.palette_.begin() + 192 * 3);

  std::vector<u8> open(static_cast<std::size_t>(kWidth) * kDreamsRows, 0);
  // Each inlane rail's two lines stop short of each other at its foot, where in Dreams the
  // flipper takes over (pd:CODE ball_collide tries the flippers' shapes before the map): shut,
  // or the inside of the rail counts as somewhere the ball can be.
  for (const auto& [x0, y0, x1, y1] : layout.feet)
    for (int i = 0, n = 2 * std::max(std::abs(x1 - x0), std::abs(y1 - y0)); i <= n; ++i)
      for (int dx = 0; dx < 2; ++dx)
        open[static_cast<std::size_t>(y0 + (y1 - y0) * i / n) * kWidth + x0 + (x1 - x0) * i / n + dx] = kShut;
  std::vector<std::pair<int, int>> seeds;
  for (const auto& [x, y] : layout.open) seeds.emplace_back(x, y);
  std::vector<u8> clear = solidAround(open, map, seeds);
  for (const auto& [x0, y0, x1, y1] : layout.thin)
    for (int y = y0; y <= y1; ++y)
      for (int dx = 0; dx < 2; ++dx) clear[static_cast<std::size_t>(y + kTop) * kWidth + x0 + dx] = 0;

  if (!layout.ramps.empty()) {
    Bytes highAngles;
    const Bytes high = readMap(need(dir / ("TBLDETHI." + ext)), highAngles);
    // A ramp ends at the line that takes the ball down off it: the fill stops there.
    std::vector<u8> ramp(open.size(), 0);
    for (std::size_t i = 0; i < ramp.size(); ++i)
      if (high[i] == surface::sensor && highAngles[i] == kGoDown) ramp[i] = kShut;
    std::vector<std::pair<int, int>> inside;
    for (const auto& [x, y] : layout.ramps) inside.emplace_back(x, y);
    const std::vector<u8> on = solidAround(ramp, high, inside);
    s.rampWalls_.assign(static_cast<std::size_t>(kPitch) * kRows, 0);
    for (int y = 0; y < kRows; ++y)
      for (int x = 0; x < kWidth; ++x)
        if (!on[static_cast<std::size_t>(y) * kWidth + x]) set(s.rampWalls_, x, y);
    for (const auto& b : levelLines(map, angles, kGoUp)) s.up_.push_back({b[0], b[1] + kTop - 2, b[2], b[3] + kTop + 2});
    for (const auto& b : levelLines(high, highAngles, kGoDown)) s.down_.push_back({b[0], b[1] + kTop - 2, b[2], b[3] + kTop + 2});
    const std::array<std::pair<const Bytes*, const Bytes*>, 2> maps{{{&map, &angles}, {&high, &highAngles}}};
    for (std::size_t level = 0; level < 2; ++level) {
      const auto& [codes, turns] = maps[level];
      s.pull_[level].assign(codes->size(), 0);
      for (std::size_t i = 0; i < codes->size(); ++i)
        if ((*codes)[i] == surface::sensor && ((*turns)[i] == kPullEased || (*turns)[i] == kPullSteep))
          s.pull_[level][i] = (*turns)[i] == kPullSteep ? kSteep : kEase;
    }
    // The colours from 128 are what stands over a ball below (pd:CODE:469f).
    s.cover_.assign(static_cast<std::size_t>(kPitch) * kRows, 0);
    for (int y = 0; y < kRows; ++y)
      for (int x = 0; x < kWidth; ++x)
        if (s.picture_[static_cast<std::size_t>(y) * kWidth + x] >= 128) set(s.cover_, x, y);
  }

  s.walls_.assign(static_cast<std::size_t>(kPitch) * kRows, 0);
  s.marks_ = s.slopes_ = s.walls_;
  for (int y = 0; y < kRows; ++y)
    for (int x = 0; x < kWidth; ++x) {
      if (clear[static_cast<std::size_t>(y) * kWidth + x]) continue;
      // what it is made of: the nearest of the map's dots, if it is at a surface at all
      u8 made = 0;
      int nearest = (kRadius + 3) * (kRadius + 3);
      for (int dy = -kRadius - 2; dy <= kRadius + 2; ++dy)
        for (int dx = -kRadius - 2; dx <= kRadius + 2; ++dx) {
          const int mx = x + dx, my = y - kTop + dy;
          if (mx < 0 || my < 0 || mx >= kWidth || my >= kDreamsRows || dx * dx + dy * dy >= nearest) continue;
          const u8 code = map[static_cast<std::size_t>(my) * kWidth + mx];
          if (stops(code)) made = code, nearest = dx * dx + dy * dy;
        }
      set(s.walls_, x, y);
      // Party Land's materials, three bits of the three masks: 7 a bumper, 3 a kicker, 6 steel.
      if (made == surface::bumper || made == surface::slingshot) set(s.marks_, x, y);
      if (made != surface::slingshot) set(s.slopes_, x, y);
    }
  // Where each rail ends, this engine's round ball finds a notch between it and the flipper's
  // round end, and settles there. Dreams has none: its rail runs on into the flipper. A piece
  // of steel bridges it, falling all the way into the top of the flipper's round end.
  for (int side = 0; side < 2; ++side) {
    const int way = side == 0 ? -1 : 1, top = kTop + layout.pivotY - 7;
    for (int i = 0; i <= 30; ++i)
      for (int down = 0; down < 3; ++down) {
        const int x = layout.pivotX[side] + way * i, y = top - i * 2 / 7 + down;
        set(s.walls_, x, y);
        set(s.slopes_, x, y);
      }
  }
  s.gates_ = readGates(map, angles);
  s.memory_ = dreams::PdMemory::load(dir / "PD.EXE");
  s.ball_ = readBall(exe);
  if (exe.size() < kHeader + kSoundSegment + kSoundSize) throw DataError("PD.EXE is too short");
  const u8* sound = exe.data() + kHeader + kSoundSegment;
  const auto list = [&](std::size_t pointer, auto& into) {
    const std::size_t at = static_cast<std::size_t>(sound[pointer] | sound[pointer + 1] << 8);
    if (at + into.size() > kSoundSize) throw DataError("PD.EXE's sound lists are not where they should be");
    std::copy_n(sound + at, into.size(), into.begin());
  };
  const std::size_t n = static_cast<std::size_t>(table);
  list(kJingleList + 2 * n, s.sounds_.jingles);
  list(kEffectList + 2 * n, s.sounds_.effects);
  list(kTuneList + 2 * n, s.sounds_.tunes);
  s.sounds_.mainTune = sound[kMainTune + n];
  s.sounds_.period = static_cast<u16>(sound[kEffectPeriod + 2 * n] | sound[kEffectPeriod + 2 * n + 1] << 8);
  s.music_ = need(dir / ("LEVEL" + std::to_string(table + 1) + ".MOD"));
  s.title_ = need(dir / "PDTIT.VGA");
  if (s.title_.size() != static_cast<std::size_t>(kTitleWidth) * kTitleRows) throw DataError("PDTIT.VGA is not the tables' banners");
  if (exe.size() < kHeader + kPaletteSegment + kTitlePalette + 768) throw DataError("PD.EXE is too short");
  std::copy_n(exe.data() + kHeader + kPaletteSegment + kTitlePalette, kTitleColours * 3, s.titleColours_.begin());
  auto numbered = [](const Bytes& codes, const Bytes& turns) {
    Bytes out(codes.size(), 0);  // (the angles from f0 up are not lines' numbers but the ramps' and pull's)
    for (std::size_t i = 0; i < codes.size(); ++i)
      if (codes[i] == surface::sensor && turns[i] < 0xf0) out[i] = turns[i];
    return out;
  };
  s.events_[0] = numbered(map, angles);
  s.events_[1].assign(map.size(), 0);
  if (!layout.ramps.empty()) {
    Bytes highAngles;
    const Bytes high = readMap(need(dir / ("TBLDETHI." + ext)), highAngles);
    s.events_[1] = numbered(high, highAngles);
  }

  const Bytes spr = need(dir / "FLIPPERS.SPR");
  if (exe.size() < layout.flipperPlaces + 2 * kFrames * 10) throw DataError("PD.EXE is too short");
  for (int side = 0; side < 2; ++side) {
    std::vector<TableScreen::Bat> frames;
    for (int f = side * kFrames; f < (side + 1) * kFrames; ++f) {
      // a word for each picture saying where it is: its width, its height, its dots
      if (spr.size() < 2u * f + 2) throw DataError("FLIPPERS.SPR is too short");
      const std::size_t from = rd16le(spr, 2u * f);
      if (from + 4 > spr.size()) throw DataError("FLIPPERS.SPR is too short");
      TableScreen::Bat bat;
      bat.width = rd16le(spr, from);
      bat.height = spr[from + 2];
      const std::size_t dots = static_cast<std::size_t>(bat.width) * bat.height;
      if (from + 4 + dots > spr.size()) throw DataError("FLIPPERS.SPR is too short");
      bat.x = rd16le(exe, layout.flipperPlaces + 10u * f);
      bat.y = rd16le(exe, layout.flipperPlaces + 10u * f + 4) + kTop;
      for (std::size_t i = 0; i < dots; ++i) bat.pixels.push_back(spr[from + 4 + i] & 0x7f);
      frames.push_back(std::move(bat));
    }
    s.bats_.push_back(std::move(frames));
  }
  return s;
}

void DreamsSpike::layRamps(Engine& e) const {
  auto list = [&](u16 at, const std::vector<Box>& boxes, std::size_t room) {
    if (boxes.size() > room) throw DataError("more changes of level than there is room for");
    for (const Box& b : boxes) {
      box(e, at, b.x0, b.y0, b.x1, b.y1);
      at = static_cast<u16>(at + zoneRec::boxOnly);
    }
    e.nativeW(at) = kNone;
  };
  list(e.A(at::transitionsUp), up_, 5);  // (as many as Party Land's lists have)
  list(e.A(at::transitionsDown), down_, 10);
}

void DreamsSpike::lay(Engine& e) const {
  auto put = [&](u16 segment, const Bytes& mask) {
    const u16 s = e.S(segment);
    for (std::size_t i = 0; i < mask.size(); ++i) e.farB(s, static_cast<u16>(i)) = mask[i];
  };
  const Bytes none(walls_.size(), 0);
  put(at::wallsGround, walls_);
  put(at::marksGround, marks_);
  put(at::slopesGround, slopes_);
  put(at::wallsRamps, rampWalls_.empty() ? none : rampWalls_);
  put(at::marksRamps, none);
  put(at::slopesRamps, rampWalls_.empty() ? none : rampWalls_);  // (steel)
  e.flattenSlopes();
  // nothing of Party Land's hides the ball
  // (where the two maps are before start-up moves them: cs:69cb)
  auto uncover = [&](u16 segment, u16 from) {
    const u16 s = e.S(segment);
    for (std::size_t i = 0; i < none.size(); ++i) e.farB(s, static_cast<u16>(from + i)) = 0;
  };
  uncover(at::coverGround, 0x580);
  uncover(at::coverRamps, 0x480);
  for (std::size_t i = 0; i < cover_.size(); ++i)
    e.farB(e.S(at::coverGround), static_cast<u16>(0x580 + i)) = cover_[i];

  // Party Land's ramps made into these, and none of the places that set off its rules.
  layRamps(e);
  for (u16 list : {at::rollTriggersGround, at::rollTriggersRamps, at::rollTriggersGroundTilted, at::rollTriggersRampsTilted,
                   at::hitTriggerList})
    e.nativeW(e.A(list)) = 0;

  // The bumpers and the two slingshots, in the order of their tops.
  const Layout& layout = layoutOf(table_);
  const u16 bumpers = e.A(at::bumpers), kickers = e.A(at::kickers);
  u16 next = bumpers;
  for (const auto& [x, y] : layout.bumpers) {
    box(e, next, x - 24, kTop + y - 24, x + 24, kTop + y + 24);
    next = static_cast<u16>(next + zoneRec::size);
  }
  if (layout.bumpers.size() < 3) e.nativeW(next) = kNone;
  box(e, kickers, layout.slings[0] - 10, kTop + layout.slingTop - 10, layout.slings[1] + 10, kTop + layout.slingBottom + 10);
  box(e, static_cast<u16>(kickers + zoneRec::size), layout.slings[2] - 10, kTop + layout.slingTop - 10, layout.slings[3] + 10,
      kTop + layout.slingBottom + 10);

  // Party Land's two lower flippers made into Ignition's: their places, what they turn about,
  // and the shape the ball meets at each step of the swing, which is the level picture turned.
  // (The box in which the ball is near one is as Party Land has it.) The upper one is taken away.
  const u16 first = e.A(at::flippers);
  for (int side = 0; side < 2; ++side) {
    const u16 record = static_cast<u16>(first + side * flipperRec::size);
    auto field = [&](u16 o) { return e.nativeW(static_cast<u16>(record + o)); };
    const int left = layout.pivotX[side] - (side == 0 ? 9 : 48), top = kTop + layout.pivotY - 26;
    field(flipperRec::x) = static_cast<u16>(left);
    field(flipperRec::y) = static_cast<u16>(top);
    field(flipperRec::originX) = static_cast<u16>(layout.pivotX[side]);
    field(flipperRec::originY) = static_cast<u16>(kTop + layout.pivotY);

    const TableScreen::Bat& level = bats_[static_cast<std::size_t>(side)][kLevel];
    const int bytes = field(flipperRec::width) * 2, rows = field(flipperRec::rows), steps = field(flipperRec::lastPicture) + 1;
    const u16 masks = e.S(side == 0 ? at::leftFlipperMasks : at::rightFlipperMasks);
    const float way = side == 0 ? 1.0f : -1.0f;  // the right one is the left one's mirror image
    u16 to = 0;
    for (int step = 0; step < steps; ++step) {
      const float turn = kSwing - 2 * kSwing * static_cast<float>(step) / static_cast<float>(steps - 1);  // down is positive
      const float c = std::cos(turn), sine = std::sin(turn);
      for (int r = 0; r < rows; ++r)
        for (int b = 0; b < bytes; ++b, ++to) {
          u8 byte = 0;
          for (int bit = 0; bit < 8; ++bit) {
            const float u = way * static_cast<float>(left + b * 8 + bit - layout.pivotX[side]);
            const float v = static_cast<float>(top + r - (kTop + layout.pivotY));
            const int x = layout.pivotX[side] + static_cast<int>(std::lround(way * (u * c + v * sine))) - level.x;
            const int y = kTop + layout.pivotY + static_cast<int>(std::lround(v * c - u * sine)) - level.y;
            if (x >= 0 && y >= 0 && x < level.width && y < level.height && level.pixels[static_cast<std::size_t>(y) * level.width + x] != 0)
              byte |= static_cast<u8>(0x80 >> bit);
          }
          e.farB(masks, to) = byte;
        }
    }
  }
  e.nativeB(static_cast<u16>(first + flipperRec::third * flipperRec::size)) = 0;

  layGates(e);
}

/// The one-way lines. Dreams stops the ball's middle at such a line; here the ball is stopped
/// by what its ring touches, so the wall that does the same stands the ball's radius beyond the
/// line. It is there only while the ball is on the side the line is shut to: put in the masks
/// before each sub-step, as the flippers are.
void DreamsSpike::layGates(Engine& e) const {
  struct Door {
    Gate line;
    std::vector<std::pair<u16, u8>> dots;  ///< byte and bit of each dot not solid anyway
    bool shut = false;
  };
  auto doors = std::make_shared<std::vector<Door>>();
  for (const Gate& g : gates_) {
    Door door{g, {}, false};
    float tx = g.x1 - g.x0, ty = g.y1 - g.y0;
    const float length = std::hypot(tx, ty);
    tx /= length, ty /= length;
    // (longer than the line at both ends, to meet the walls beside it, and three dots thick)
    for (float along = -kRadius; along <= length + kRadius; along += 0.5f)
      for (float out = kRadius; out <= kRadius + 2; out += 0.5f) {
        const int x = static_cast<int>(std::lround(g.x0 + tx * along + g.nx * out));
        const int y = static_cast<int>(std::lround(g.y0 + ty * along + g.ny * out));
        if (x < 0 || y < 0 || x >= kWidth || y >= kRows) continue;
        const u16 at = static_cast<u16>(y * kPitch + (x >> 3));
        const u8 bit = static_cast<u8>(0x80 >> (x & 7));
        if (!(walls_[at] & bit)) door.dots.emplace_back(at, bit);
      }
    doors->push_back(std::move(door));
  }
  const auto crest = layoutOf(table_).crest;
  // the lines that change the pull, followed along the ball's way
  struct Pull {
    Bytes lines[2];
    int x = 0, y = 0;
    bool steep = false, followed = false;
  };
  auto pull = std::make_shared<Pull>(Pull{{pull_[0], pull_[1]}});
  e.beforeProbe = [&e, doors, crest, pull] {
    if (e.B(at::ballHidden) == kSet) {
      pull->steep = pull->followed = false;
    } else if (!pull->lines[0].empty()) {
      const Bytes& lines = pull->lines[e.B(at::layer) == layers::ramps ? 1 : 0];
      const int cx = e.W(at::ballX).s() + 7, cy = e.W(at::ballY).s() + 7 - kTop;
      const int fx = pull->followed ? pull->x : cx, fy = pull->followed ? pull->y : cy;
      const int n = std::max({std::abs(cx - fx), std::abs(cy - fy), 1});
      for (int i = 1; i <= n && n < 32; ++i) {  // (further is the ball put somewhere, not moving)
        const int x = fx + (cx - fx) * i / n, y = fy + (cy - fy) * i / n;
        for (int beside = 0; beside < 2; ++beside) {  // (so that no slanting line is slipped through)
          if (x + beside < 0 || x + beside >= kWidth || y < 0 || y >= kDreamsRows) continue;
          if (const u8 line = lines[static_cast<std::size_t>(y * kWidth + x + beside)]) pull->steep = line == kSteep;
        }
      }
      pull->x = cx, pull->y = cy, pull->followed = true;
      // the engine's own pull, and on a climb as much again as Dreams adds to its own
      if (pull->steep)
        e.W(at::ballVy) = static_cast<u16>(e.W(at::ballVy).s() + (e.W(at::gravityY).s() * (kPullUp - kPull) + kPull / 2) / kPull);
    }
    if (crest.right != 0 && e.B(at::layer) == layers::ramps) {
      const int cx = e.W(at::ballX).s() + 7, cy = e.W(at::ballY).s() + 7 - kTop;
      const i16 vx = e.W(at::ballVx).s();
      if (cx >= crest.left && cx <= crest.right && cy <= crest.bottom && vx > -300 && vx < 300)
        e.W(at::ballVx) = static_cast<u16>(static_cast<i16>(vx + 8));
    }
    const float x = static_cast<float>(e.W(at::ballX).s() + 7), y = static_cast<float>(e.W(at::ballY).s() + 7);
    const u16 walls = e.S(at::wallsGround), slopes = e.S(at::slopesGround);
    for (Door& d : *doors) {
      const Gate& g = d.line;
      const float mx = (g.x0 + g.x1) / 2, my = (g.y0 + g.y1) / 2;
      // how far the ball is past the line, the way it is shut to; and whether it is by it at all
      const float past = (x - mx) * g.nx + (y - my) * g.ny;
      const bool by = std::hypot(x - mx, y - my) < std::hypot(g.x1 - g.x0, g.y1 - g.y0) / 2 + 4 * kRadius;
      // shut once the ball is wholly on that side; open again only when it has gone from there,
      // or is well over the other side, further than a fast ball sinks into the wall before it
      // is thrown back; in between, as it was
      bool shut = d.shut;
      if (!by || past > kRadius + 4) shut = false;
      else if (past < -2) shut = true;
      if (shut == d.shut) continue;
      d.shut = shut;
      for (const auto& [at, bit] : d.dots) {
        for (const u16 segment : {walls, slopes}) {  // (both: steel)
          u8& byte = e.farB(segment, at);
          byte = static_cast<u8>(shut ? byte | bit : byte & ~bit);
        }
      }
    }
  };
}

MenuBanner DreamsSpike::banner() const {
  // Widened to the four tables' banners' width, a row to a row, in the middle of the height one
  // of those takes. (A colour past the 240 is black, for what is round it.)
  constexpr u8 kBlack = 255;
  constexpr int kAbove = (MenuBanner::kRows - kBannerRows) / 2;
  MenuBanner banner;
  banner.colours = titleColours_;
  banner.dots.assign(static_cast<std::size_t>(MenuBanner::kWidth) * MenuBanner::kRows, kBlack);
  for (int y = 0; y < kBannerRows; ++y)
    for (int x = 0; x < MenuBanner::kWidth; ++x)
      banner.dots[static_cast<std::size_t>(kAbove + y) * MenuBanner::kWidth + static_cast<std::size_t>(x)] =
          title_[static_cast<std::size_t>(table_ * kBannerStep + y) * kTitleWidth + static_cast<std::size_t>(x * kTitleWidth / MenuBanner::kWidth)];
  return banner;
}

void DreamsSpike::colour(Engine& e) const {
  // Party Land's lamps are not in this picture: none of them is to colour anything.
  for (u16 light = 1, lights = e.kw(at::lightCountInsn, 1); light <= lights; ++light) {
    const u16 record = e.W(at::lightRecords, static_cast<u16>((light - 1) * 2));
    e.nativeB(static_cast<u16>(record + lightRec::bytes)) = 0;
  }
  for (u16 i = 0; i < 768; ++i) {
    e.CB(at::palette, i) = palette_[i];
    e.colours()[i] = palette_[i];
  }
}

}  // namespace encore
