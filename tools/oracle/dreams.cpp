// The referee for Pinball Dreams' rules (docs/dreams.md): PD.EXE's own routines, run on the
// referee's processor, and ours (engine/dreams/PdRules), given the same ball; after each
// frame the two data segments must be the same, byte for byte. No video or sound: the few
// routines of a frame that only draw are made to return at once.
//
//   encore-oracle-dreams <PinballDreams dir> [seeds] [frames] [table: 1 Ignition, 2 Steel Wheel, 3 Beat Box]
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <vector>

#include "Cpu.h"
#include "core/File.h"
#include "engine/dreams/PdPhysics.h"
#include "engine/dreams/PdRules.h"

using namespace encore;
using namespace encore::dreams;

namespace {

constexpr u16 kLoad = 0x0100, kData = 0x0a59, kMaps = 0x1450, kStack = 0x9000, kBack = 0xfff0;
constexpr std::size_t kMapsSize = 0x6d90;  ///< the maps' segment, to the next one
constexpr std::size_t kCompared = 0x9f6b;  ///< the data segment's end

struct Flat : oracle::Bus {
  std::vector<u8> ram = std::vector<u8>(1u << 20);
  u8 read(u32 a) override { return ram[a & 0xfffff]; }
  void write(u32 a, u8 v) override { ram[a & 0xfffff] = v; }
  u8 portIn(u16) override { return oracle::kOpenBus; }
  void portOut(u16, u8) override {}
  bool interrupt(u8) override { return true; }
};

struct Original {
  Flat bus;
  oracle::Cpu cpu{bus};
  PdRules::Line line{};            ///< the characters it has had drawn (pd:2a9e: DL at column 91c1)
  std::set<std::size_t> relocated;  ///< places in the data segment that hold where it was loaded

  explicit Original(const Bytes& exe) {
    const std::size_t header = rd16le(exe, 8) * 16u;
    for (std::size_t i = header; i < exe.size() && i - header + (kLoad << 4) < bus.ram.size(); ++i) bus.ram[(kLoad << 4) + i - header] = exe[i];
    for (std::size_t i = 0; i < rd16le(exe, 6); ++i) {
      const std::size_t at = rd16le(exe, 0x18) + i * 4;
      const u32 where = (static_cast<u32>(kLoad + rd16le(exe, at + 2)) << 4) + rd16le(exe, at);
      const u16 v = static_cast<u16>(bus.ram[where] + (bus.ram[where + 1] << 8) + kLoad);
      relocated.insert(where - (static_cast<u32>(kLoad + kData) << 4));
      relocated.insert(where + 1 - (static_cast<u32>(kLoad + kData) << 4));
      bus.ram[where] = static_cast<u8>(v);
      bus.ram[where + 1] = static_cast<u8>(v >> 8);
    }
    for (std::size_t i = 0x894b; i < kCompared; ++i) data(static_cast<u16>(i)) = 0;
    // drawing only: a character's dots and two waits
    line.fill(' ');
    for (u16 routine : {0x2a9e, 0x2a2c, 0x2a14}) bus.ram[(kLoad << 4) + routine] = oracle::op::ret;
  }
  u8& maps(u16 at) { return bus.ram[(static_cast<u32>(kLoad + kMaps) << 4) + at]; }
  u8& data(u16 at) { return bus.ram[(static_cast<u32>(kLoad + kData) << 4) + at]; }
  void call(u16 routine) {
    cpu.s[oracle::Cpu::CS] = kLoad;
    cpu.s[oracle::Cpu::DS] = cpu.s[oracle::Cpu::ES] = kLoad + kData;
    cpu.s[oracle::Cpu::SS] = kStack;
    cpu.r[oracle::Cpu::SP] = 0xfffe;
    cpu.push(kBack);
    cpu.ip = routine;
    for (int i = 0; cpu.ip != kBack; ++i) {
      if (i > 3000000) throw std::runtime_error("PD.EXE did not return, at " + cpu.where());
      if (cpu.ip == 0x2a9e && cpu.s[oracle::Cpu::CS] == kLoad && data(0x91c1) < line.size())
        line[data(0x91c1)] = static_cast<u8>(cpu.r[oracle::Cpu::DX]);
      cpu.step();
    }
  }
};

/// The files a table's maps are in.
Bytes mapFile(const std::filesystem::path& dir, const char* name, int table) {
  const auto bytes = file::readAll(dir / (std::string(name) + "." + (table == 0 ? "IGN" : table == 1 ? "STW" : table == 2 ? "BBX" : "NTM")));
  return bytes ? *bytes : Bytes{};
}

/// The ball, a whole frame of play at a time (pd:0682): the ball, the nudge, the plunger and the
/// rules, from a ball let go anywhere, with keys pressed at random. True where they differ.
bool ballRun(const std::filesystem::path& dir, const Bytes& exe, int table, int seed, int frames, std::vector<bool>& reached) {
  std::mt19937 rng(static_cast<unsigned>(seed));
  auto below = [&](unsigned n) { return static_cast<unsigned>(rng() % n); };
  Original pd(exe);
  pd.cpu.coverage = &reached;
  pd.cpu.coverageSegment = kLoad;
  PdMemory mine = PdMemory::load(dir / "PD.EXE");
  PdRules rules(mine);
  PdPhysics ball(mine);
  const Bytes lower = mapFile(dir, "TBLDETLO", table), upper = table ? mapFile(dir, "TBLDETHI", table) : Bytes{};
  const std::size_t header = rd16le(exe, 8) * 16u;
  ball.load(ByteView(exe).subspan(header + kMaps * 16u, kMapsSize), lower, upper);
  for (std::size_t i = 0; i < kMapsSize; ++i) pd.maps(static_cast<u16>(i)) = ball.maps()[i];
  rules.setup(table);
  ball.setup(table);
  pd.data(at::tableNumber) = static_cast<u8>(table);
  pd.call(table == 0 ? 0x07a9 : table == 1 ? 0x0901 : table == 2 ? 0x0a59 : 0x0bb7);
  pd.call(0x0e08);
  for (u16 i : {0x6563, 0x6564, 0x9c14, 0x64de, 0x64df, 0x64e0, 0x64e1, 0x64e2}) pd.data(i) = mine.data[i];
  pd.call(0x1dba);
  pd.cpu.r[oracle::Cpu::BX] = 0x80b3;
  pd.call(0x1dda);
  rules.resetBall();  // as a game starts (pd:0fe0)
  pd.call(0x0fe0);

  auto set = [&](u16 where, u16 v) {
    mine.w(where, v);
    pd.data(where) = static_cast<u8>(v);
    pd.data(static_cast<u16>(where + 1)) = static_cast<u8>(v >> 8);
  };
  auto setByte = [&](u16 where, u8 v) { mine.b(where, v), pd.data(where) = v; };

  for (int frame = 0; frame < frames; ++frame) {
    if (frame % 700 == 0 || (mine.b(0x8f94) == 0xff)) {  // a ball let go somewhere
      setByte(0x8f94, 0);
      const unsigned where = below(4);
      const unsigned x = where == 0 ? 304 : where == 1 ? 60 + below(180) : 16 + below(280);
      const unsigned y = where == 0 ? 500 : where == 1 ? 440 + below(80) : 20 + below(480);
      set(0x9c26, static_cast<u16>(below(1024))), set(0x9c27, static_cast<u16>(x * 4));
      set(0x9c29, static_cast<u16>(below(1024))), set(0x9c2a, static_cast<u16>(y * 4));
      // (the two overlap by a byte, as the program has them: the fraction after the place)
      set(0x9c2e, static_cast<u16>(static_cast<int>(below(3000)) - 1500));
      set(0x9c30, static_cast<u16>(static_cast<int>(below(3000)) - 1500));
    }
    // the keys, held for a while
    const auto key = [&](u16 where, u8 bit, unsigned often) {
      if (below(often) == 0) setByte(where, mine.b(where) ^ bit);
    };
    key(0x9b96, 0x04, 12), key(0x9b97, 0x40, 12), key(0x9b98, 0x02, 90), key(0x9b9b, 0x01, 50);
    if (mine.b(0x8f6d) && below(60) == 0) setByte(0x8f6d, 0);  // a hole lets it go
    if (mine.w(0x8f5f) == 9) set(0x8f5f, 5);
    if (below(2000) == 0) setByte(0x8e93, mine.b(0x8e93) ? 0 : 0xff);  // tilted
    if (mine.b(0x91c3) || mine.b(0x91c2))
      if (below(20) == 0) set(0x91c2, 0), setByte(0x8f90, 0);
    if (mine.b(0x8f61) && below(200) == 0) setByte(0x8f61, 0);
    set(at::clock, static_cast<u16>(mine.w(at::clock) + 1));
    for (u16 i : {0x8769, 0x876a}) pd.data(i) = 0xff, mine.data[i] = 0xff;

    try {
      ball.frame();
      ball.nudge();
      ball.plunger();
      rules.frame();
      while (rules.busy()) rules.frame();
      pd.call(0x1115);
      pd.call(0x11d3);
      pd.call(0x131e);
      pd.call(0x1476);
    } catch (const std::exception& e) {
      std::printf("ball seed %d frame %d: %s\n", seed, frame, e.what());
      return true;
    }
    int differences = 0;
    for (std::size_t i = 0; i < kCompared; ++i)
      if (mine.data[i] != pd.data(static_cast<u16>(i)) && !pd.relocated.count(i))
        if (differences++ < 12) std::printf("ball seed %d frame %d: [%04zx] ours %02x, PD.EXE %02x\n", seed, frame, i, mine.data[i], pd.data(static_cast<u16>(i)));
    for (std::size_t i = 0; i < kMapsSize; ++i)
      if (ball.maps()[i] != pd.maps(static_cast<u16>(i)))
        if (differences++ < 16) std::printf("ball seed %d frame %d: map [%04zx] ours %02x, PD.EXE %02x\n", seed, frame, i, ball.maps()[i], pd.maps(static_cast<u16>(i)));
    if (differences) return true;
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: encore-oracle-dreams <PinballDreams dir> [seeds] [frames]\n");
    return 2;
  }
  const std::filesystem::path path = std::filesystem::path(argv[1]) / "PD.EXE";
  const auto exe = file::readAll(path);
  if (!exe) {
    std::fprintf(stderr, "cannot read %s\n", path.string().c_str());
    return 2;
  }
  const int seeds = argc > 2 ? std::atoi(argv[2]) : 20, frames = argc > 3 ? std::atoi(argv[3]) : 20000;
  const int table = argc > 4 ? std::atoi(argv[4]) - 1 : 0;
  std::set<u16> handlers;
  std::vector<bool> reached(0x10000);
  int bad = 0, released = 0;

  for (int seed = 1; seed <= seeds; ++seed) {
    std::mt19937 rng(static_cast<unsigned>(seed));
    auto below = [&](unsigned n) { return static_cast<unsigned>(rng() % n); };
    Original pd(*exe);
    pd.cpu.coverage = &reached;
    pd.cpu.coverageSegment = kLoad;
    PdMemory mine = PdMemory::load(path);
    pd.bus.ram[(kLoad << 4) + 0x0cfd] = oracle::op::ret;  // the flippers' shapes are the ball's
    PdRules rules(mine);
    rules.setup(table);
    pd.data(at::tableNumber) = static_cast<u8>(table);
    pd.call(table == 0 ? 0x07a9 : table == 1 ? 0x0901 : table == 2 ? 0x0a59 : 0x0bb7);
    pd.call(0x0e08);
    for (u16 i : {0x6563, 0x6564, 0x9c14, 0x64de, 0x64df, 0x64e0, 0x64e1, 0x64e2}) pd.data(i) = mine.data[i];

    auto set = [&](u16 where, u16 v) {
      mine.w(where, v);
      pd.data(where) = static_cast<u8>(v);
      pd.data(static_cast<u16>(where + 1)) = static_cast<u8>(v >> 8);
    };
    auto setByte = [&](u16 where, u8 v) {
      mine.b(where, v);
      pd.data(where) = v;
    };
    // where there is something to hit
    struct Box { u16 x0, y0, x1, y1; };
    std::vector<Box> boxes;
    // (on the playfield, and on the ramps: pd:2183's lists)
    for (u16 list : {at::hitRects, at::lanesA, at::lanesB, u16{0x8978}, u16{0x897c}, u16{0x8980}})
      for (u16 r = mine.w(list); mine.w(r) != 0xffff; r = static_cast<u16>(r + 10)) {
        boxes.push_back({mine.w(r), mine.w(r + 2), mine.w(r + 4), mine.w(r + 6)});
        if (list != at::hitRects && list != 0x8978) continue;
        for (u16 t = mine.w(mine.w(r + 8)); t != 0; t = mine.w(t + 4)) boxes.push_back({mine.w(t + 6), mine.w(t + 8), mine.w(t + 10), mine.w(t + 12)});
      }
    std::vector<u8> events;
    for (u16 i = 1; mine.w(mine.w(at::holes) + i * 2) != 0xffff && i < 64; ++i)
      if (mine.w(mine.w(at::holes) + i * 2) != 0) events.push_back(static_cast<u8>(i));

    // and every object with something to do, to be run without waiting for the ball to earn it
    std::vector<u16> objects;
    for (u32 o = 0; o + 0x30 < kCompared; ++o) {
      if (mine.b(static_cast<u16>(o)) != 0x1e && mine.b(static_cast<u16>(o)) != 0x1f) continue;
      const u16 h = mine.w(static_cast<u16>(o + 0x16));
      for (u16 known : {0x3bfd, 0x3c6a, 0x3d38, 0x3dbd, 0x3dd8, 0x3df5, 0x3dfb, 0x3e16, 0x3e4d, 0x3e71, 0x3f53, 0x4134, 0x4167})
        if (h == known) objects.push_back(static_cast<u16>(o));
    }

    bool failed = false;
    for (int frame = 0; frame < frames && !failed; ++frame) {
      if (below(900) == 0) {  // another player's turn
        const unsigned p = below(3);
        rules.setPlayer(static_cast<int>(p));
        for (u16 i : {0x64de, 0x64e0, 0x64e1, 0x64e2}) pd.data(i) = mine.data[i];
      }
      set(at::clock, static_cast<u16>(frame));
      if (table != 0 && below(300) == 0) {  // up onto the ramps, or down
        const bool upper = below(2) != 0;
        rules.setLevel(upper);
        pd.cpu.r[oracle::Cpu::AX] = upper ? 0x00fe : 0x00fd;
        pd.call(0x2176);
      }
      if (below(8) == 0) {
        const Box& box = boxes[below(static_cast<unsigned>(boxes.size()))];
        set(at::ballX, static_cast<u16>(box.x0 + below(box.x1 - box.x0 + 1u)));
        set(at::ballY, static_cast<u16>(box.y0 + below(box.y1 - box.y0 + 1u)));
      } else if (below(10) == 0) {
        set(at::ballX, static_cast<u16>(below(320)));
        set(at::ballY, static_cast<u16>(below(512)));
      }
      if (below(60) == 0 && !events.empty()) setByte(at::mapEvent, events[below(static_cast<unsigned>(events.size()))]);
      if (below(100) == 0) setByte(0x8f93, 0xff);          // a flipper, which turns the lamps
      if (below(2000) == 0) setByte(0x8f72, 0xff);
      if (mine.b(0x91c3) || mine.b(0x91c2)) {              // the display has shown the message
        if (below(20) == 0) { set(0x91c2, 0); setByte(0x8f90, 0); }
      }
      if (mine.b(0x8f61) && below(200) == 0) setByte(0x8f61, 0);  // the next ball is served

      if (below(150) == 0 && !objects.empty() && mine.w(at::eventTop) < at::eventStack + 64) {
        const u16 top = mine.w(at::eventTop);
        set(top, 0);
        set(static_cast<u16>(top + 2), objects[below(static_cast<unsigned>(objects.size()))]);
        set(at::eventTop, static_cast<u16>(top + 4));
      }

      bool full = false;  // a lock with a ball in it
      for (u16 lock = mine.w(0x8990); !(mine.w(lock) & 0x8000); lock = static_cast<u16>(lock + 6)) full |= (mine.w(static_cast<u16>(lock + 4)) & 0x8000) != 0;
      try {
        if (below(1500) == 0) {
          rules.newBall();
          pd.call(0x1b57);
        }
        if (below(1500) == 0) {
          rules.resetBall();
          pd.call(0x0fe0);
        }
        if (full && below(100) == 0) {
          rules.releaseLocked();
          pd.call(0x189b);
          ++released;
        }
      } catch (const std::exception& e) {
        std::printf("seed %d frame %d: %s\n", seed, frame, e.what());
        failed = true;
        break;
      }

      try {
        for (u16 i = at::eventStack; i < mine.w(at::eventTop); i += 4)
          handlers.insert(mine.w(mine.w(i + 2) + 0x16));
        // the sound requests are the driver's to take each frame: cleared, so that a frame which
        // asks again must ask in both
        for (u16 i : {0x8769, 0x876a}) pd.data(i) = 0xff, mine.data[i] = 0xff;
        rules.frame();
        while (rules.busy()) rules.frame();
        pd.call(0x1476);
      } catch (const std::exception& e) {
        std::printf("seed %d frame %d: %s\n", seed, frame, e.what());
        failed = true;
        break;
      }
      int differences = 0;
      for (std::size_t i = 0; i < pd.line.size(); ++i)
        if (rules.line()[i] != pd.line[i]) {
          if (differences++ < 8) std::printf("seed %d frame %d: column %zu shows ours '%c', PD.EXE '%c'\n", seed, frame, i, rules.line()[i], pd.line[i]);
          failed = true;
        }
      for (std::size_t i = 0; i < kCompared; ++i)
        if (mine.data[i] != pd.data(static_cast<u16>(i)) && !pd.relocated.count(i)) {
          if (differences++ < 8) std::printf("seed %d frame %d: [%04zx] ours %02x, PD.EXE %02x\n", seed, frame, i, mine.data[i], pd.data(static_cast<u16>(i)));
          failed = true;
        }
    }
    bad += failed ? 1 : 0;
  }

  int balls = 0, ballSteps = 0;
  std::vector<bool> ran(0x10000);
  for (int seed = 1; seed <= seeds; ++seed) balls += ballRun(argv[1], *exe, table, seed, frames, ran) ? 1 : 0;
  for (std::size_t i = 0x1a8e; i < 0x28bd; ++i) ballSteps += ran[i];
  std::printf("%d of %d seeds differ with the ball moving (%d of its instructions reached)\n", balls, seeds, ballSteps);
  std::printf("%d of %d seeds differ\nhandlers met:", bad, seeds);
  for (u16 h : handlers) std::printf(" %04x", h);
  int steps = 0;
  for (std::size_t i = 0x2c17; i < 0x4190; ++i) steps += reached[i];
  std::printf("\nrule instructions of PD.EXE reached: %d\nlocked balls given back: %d\n", steps, released);
  return bad || balls ? 1 : 0;
}
