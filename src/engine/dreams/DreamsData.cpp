// (see DreamsData.h)
#include "engine/dreams/DreamsData.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/Error.h"
#include "core/File.h"
#include "engine/table/Engine.h"

namespace encore {
namespace {

constexpr int kWidth = 320, kDreamsRows = 512, kRows = 576, kPitch = kWidth / 8;
/// Dreams' table stands at the bottom of this one, so that the drain is where the engine's is.
constexpr int kTop = kRows - kDreamsRows;
/// PD.EXE's maps' segment (1450), to the next one.
constexpr std::size_t kMapSegment = 0x1450 * 16, kMapSegmentSize = 0x6d90;

/// PD.EXE: the header's size, and the segment the tables' palettes are in.
constexpr std::size_t kHeader = 1024, kPaletteSegment = 0x70c * 16, kTitlePalette = 0x2e50;

/// PD.EXE's sound segment (pd:CODE:1c0d), and where its lists are in it, each a word for each
/// table: pointers to the jingles' places at 3ae, the effects' samples at 4ba7 and the tunes'
/// places at 3a2 (from its third word), the main tunes a byte each at 3ba, and the effects'
/// period at 4baf.
constexpr std::size_t kSoundSegment = 0x1c0d * 16, kJingleList = 0x3ae, kEffectList = 0x4ba7, kTuneList = 0x3a2 + 2 * 2,
                      kMainTune = 0x3ba, kEffectPeriod = 0x4baf, kSoundSize = 0x4c10;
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
  bool ramps;                 ///< whether it has a second level
};

const Layout& layoutOf(int table) {
  static const Layout layouts[4] = {
      {"IGN", 0x1ea8, 125, 0x1265c, false},
      {"STW", 0x20d6, 110, 0x126c0, true},
      {"BBX", 0x22aa, 115, 0x126c0, true},
      {"NTM", 0x249c, 126, 0x126c0, true},
  };
  if (table < 0 || table > 3) throw DataError("that Dreams table is not ported");
  return layouts[table];
}

Bytes need(const std::filesystem::path& path) {
  auto bytes = file::readAll(path);
  if (!bytes) throw DataError("cannot read " + path.string());
  return std::move(*bytes);
}

/// Where a flipper turns about. PD.EXE draws it as five pictures, each its level one turned; so
/// the pictures are one shape and one point stands still between any two of them. That point is
/// found from where the lit dots lie (their middle, and the way their length runs) in the
/// picture at rest and in the one raised.
struct Axis { int x, y; };
Axis axisBetween(const TableScreen::Bat& rest, const TableScreen::Bat& raised) {
  struct Lie { double x, y, angle; };
  const auto lie = [](const TableScreen::Bat& bat) {
    double sx = 0, sy = 0;
    long n = 0;
    for (int y = 0; y < bat.height; ++y)
      for (int x = 0; x < bat.width; ++x)
        if (bat.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(bat.width) + static_cast<std::size_t>(x)])
          sx += bat.x + x, sy += bat.y + y, ++n;
    if (n == 0) throw DataError("a flipper's picture has nothing in it");
    const double mx = sx / static_cast<double>(n), my = sy / static_cast<double>(n);
    double xx = 0, yy = 0, xy = 0;
    for (int y = 0; y < bat.height; ++y)
      for (int x = 0; x < bat.width; ++x)
        if (bat.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(bat.width) + static_cast<std::size_t>(x)]) {
          const double dx = bat.x + x - mx, dy = bat.y + y - my;
          xx += dx * dx, yy += dy * dy, xy += dx * dy;
        }
    return Lie{mx, my, 0.5 * std::atan2(2 * xy, xx - yy)};
  };
  const Lie a = lie(rest), b = lie(raised);
  double turn = b.angle - a.angle;
  while (turn > 1.57079633) turn -= 3.14159265;
  while (turn < -1.57079633) turn += 3.14159265;
  if (std::abs(turn) < 0.17453293) throw DataError("a flipper's pictures hardly turn");
  const double c = std::cos(turn), s = std::sin(turn);
  const double bx = b.x - (c * a.x - s * a.y), by = b.y - (s * a.x + c * a.y);
  const double d = (1 - c) * (1 - c) + s * s;
  return {static_cast<int>(std::lround(((1 - c) * bx - s * by) / d)), static_cast<int>(std::lround((s * bx + (1 - c) * by) / d))};
}

void set(Bytes& mask, int x, int y) { mask[static_cast<std::size_t>(y) * kPitch + (x >> 3)] |= static_cast<u8>(0x80 >> (x & 7)); }

}  // namespace

DreamsData DreamsData::load(const std::filesystem::path& dir, int table) {
  const Layout& layout = layoutOf(table);
  const std::string ext = layout.ext;
  const Bytes exe = need(dir / "PD.EXE"), art = need(dir / ("TABLE2M." + ext));
  if (art.size() != static_cast<std::size_t>(kWidth) * kDreamsRows) throw DataError("TABLE2M." + ext + " is not a table's picture");
  if (exe.size() < kHeader + kPaletteSegment + layout.palette + static_cast<std::size_t>(layout.colours) * 3)
    throw DataError("PD.EXE is too short");

  DreamsData s;
  s.table_ = table;
  s.picture_.assign(static_cast<std::size_t>(kWidth) * kRows, 0);
  std::copy(art.begin(), art.end(), s.picture_.begin() + static_cast<std::ptrdiff_t>(kTop) * kWidth);
  // As PD.EXE loads it (pd:CODE:2959): the table's colours, black up to 128, and the first 64
  // twice more.
  const u8* from = exe.data() + kHeader + kPaletteSegment + layout.palette;
  std::copy_n(from, layout.colours * 3, s.palette_.begin());
  std::copy_n(from, 64 * 3, s.palette_.begin() + 128 * 3);
  std::copy_n(from, 64 * 3, s.palette_.begin() + 192 * 3);

  if (layout.ramps) {
    // The colours from 128 are what stands over a ball below (pd:CODE:469f).
    s.cover_.assign(static_cast<std::size_t>(kPitch) * kRows, 0);
    for (int y = 0; y < kRows; ++y)
      for (int x = 0; x < kWidth; ++x)
        if (s.picture_[static_cast<std::size_t>(y) * kWidth + x] >= 128) set(s.cover_, x, y);
  }
  // the ball's maps, as PD.EXE loads them into their segment (pd:06ed)
  if (exe.size() < kHeader + kMapSegment + kMapSegmentSize) throw DataError("PD.EXE is too short");
  s.mapSegment_.assign(exe.begin() + kHeader + kMapSegment, exe.begin() + kHeader + kMapSegment + kMapSegmentSize);
  s.lowerMap_ = need(dir / ("TBLDETLO." + ext));
  if (layout.ramps) s.upperMap_ = need(dir / ("TBLDETHI." + ext));
  if (dreams::PdPhysics::kLowerMap + s.lowerMap_.size() > dreams::PdPhysics::kUpperMap ||
      dreams::PdPhysics::kUpperMap + s.upperMap_.size() > kMapSegmentSize)
    throw DataError("the collision maps are too long");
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
  for (int side = 0; side < 2; ++side) {
    const auto& frames = s.bats_[static_cast<std::size_t>(side)];
    const Axis axis = axisBetween(frames.front(), frames.back());
    s.axes_[static_cast<std::size_t>(side)] = {axis.x, axis.y - kTop};
  }
  return s;
}

void DreamsData::lay(Engine& e) const {
  // nothing of Party Land's hides the ball
  // (where the two maps are before start-up moves them: cs:69cb)
  const std::size_t mask = static_cast<std::size_t>(kPitch) * kRows;
  auto uncover = [&](u16 segment, u16 from) {
    const u16 s = e.S(segment);
    for (std::size_t i = 0; i < mask; ++i) e.farB(s, static_cast<u16>(from + i)) = 0;
  };
  uncover(at::coverGround, 0x580);
  uncover(at::coverRamps, 0x480);
  for (std::size_t i = 0; i < cover_.size(); ++i)
    e.farB(e.S(at::coverGround), static_cast<u16>(0x580 + i)) = cover_[i];

  // none of the places that set off Party Land's rules (the ball is PD.EXE's: PdPhysics)
  for (u16 list : {at::rollTriggersGround, at::rollTriggersRamps, at::rollTriggersGroundTilted, at::rollTriggersRampsTilted,
                   at::hitTriggerList})
    e.nativeW(e.A(list)) = 0;

  // Party Land's two lower flippers made into Ignition's: their places, what they turn about,
  // and the shape the ball meets at each step of the swing, which is the level picture turned.
  // (The box in which the ball is near one is as Party Land has it.) The upper one is taken away.
  const u16 first = e.A(at::flippers);
  for (int side = 0; side < 2; ++side) {
    const u16 record = static_cast<u16>(first + side * flipperRec::size);
    auto field = [&](u16 o) { return e.nativeW(static_cast<u16>(record + o)); };
    const int pivotX = axes_[static_cast<std::size_t>(side)][0], pivotY = axes_[static_cast<std::size_t>(side)][1];
    const int left = axes_[static_cast<std::size_t>(side)][0] - (side == 0 ? 9 : 48), top = kTop + axes_[static_cast<std::size_t>(side)][1] - 26;
    field(flipperRec::x) = static_cast<u16>(left);
    field(flipperRec::y) = static_cast<u16>(top);
    field(flipperRec::originX) = static_cast<u16>(axes_[static_cast<std::size_t>(side)][0]);
    field(flipperRec::originY) = static_cast<u16>(kTop + axes_[static_cast<std::size_t>(side)][1]);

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
            const float u = way * static_cast<float>(left + b * 8 + bit - pivotX);
            const float v = static_cast<float>(top + r - (kTop + pivotY));
            const int x = pivotX + static_cast<int>(std::lround(way * (u * c + v * sine))) - level.x;
            const int y = kTop + pivotY + static_cast<int>(std::lround(v * c - u * sine)) - level.y;
            if (x >= 0 && y >= 0 && x < level.width && y < level.height && level.pixels[static_cast<std::size_t>(y) * level.width + x] != 0)
              byte |= static_cast<u8>(0x80 >> bit);
          }
          e.farB(masks, to) = byte;
        }
    }
  }
  e.nativeB(static_cast<u16>(first + flipperRec::third * flipperRec::size)) = 0;
}

MenuBanner DreamsData::banner() const {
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

void DreamsData::colour(Engine& e) const {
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
