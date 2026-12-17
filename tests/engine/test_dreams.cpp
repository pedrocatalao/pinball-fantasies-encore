// The Ignition trial's walls against Dreams' own rule. Dreams tests the ball as a single point
// against the lines of its collision map, so those lines bound where its middle can be; this
// engine tests a ring of points against walls. Whatever walls are made from the map, the two
// must come to the same places: a dot reached here that Dreams' ball could not reach is a wall
// fallen through, and one it could that is not reached here is a way shut.
// Needs TABLE1.PRG (GameDir.h) and Pinball Dreams' files (ENCORE_DREAMS); skipped without them.
#include <array>
#include <cmath>
#include <cstdlib>
#include <random>
#include <utility>
#include <vector>

#include "GameDir.h"
#include "Test.h"
#include "core/File.h"
#include "engine/dreams/DreamsSpike.h"
#include "engine/game/TableGame.h"
#include "engine/table/PartyLand.h"

using namespace encore;

TEST(dreams_walls_keep_the_ball_where_dreams_does) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  const auto prg = file::readAll(test::gameDir() / "TABLE1.PRG");
  if (!dreams || !prg) return;
  const std::filesystem::path dir = dreams;
  PartyLand e(*prg);
  DreamsSpike::load(dir).lay(e);

  constexpr int W = 320, H = 576, kTop = H - 512;
  // the map's lines, but for the two kinds the ball crosses
  const auto map = *file::readAll(dir / "TBLDETLO.IGN");
  std::vector<u8> line(W * H, 0);
  std::size_t next = 0;
  for (int y = 0; y < 512; ++y)
    for (int half = 0; half < 2; ++half) {
      u8 v = map[next++];
      if (v == 0xff) continue;
      std::vector<u8> codes{static_cast<u8>(v & 0x7f)};
      while (!(v & 0x80)) v = map[next++], codes.push_back(v & 0x7f);
      next += codes.size();
      for (const u8 code : codes) {
        const int x = map[next++] + half * 256;
        if (x < W && code != 15 && code != 31) line[(y + kTop) * W + x] = 1;
      }
    }
  // and the flippers, which shut the foot of each rail
  for (const auto& [x0, y0, x1, y1] : {std::array{89, 445, 75, 466}, std::array{200, 445, 214, 466}})
    for (int i = 0; i <= 42; ++i)
      for (int dx = 0; dx < 2; ++dx) line[(y0 + (y1 - y0) * i / 42 + kTop) * W + x0 + (x1 - x0) * i / 42 + dx] = 1;

  auto wall = [&](int x, int y) {
    if (y >= H) return false;
    if (x < 0 || y < 0 || x >= W) return true;
    return (e.farB(e.S(at::wallsGround), static_cast<u16>(y * 40 + (x >> 3))) & (0x80 >> (x & 7))) != 0;
  };
  // the ring of 44 points this engine tests round the ball's middle (a quarter of it, turned)
  constexpr std::pair<int, int> kQuarter[11] = {{8, 0}, {8, 1}, {8, 2}, {7, 3}, {7, 4}, {6, 5}, {5, 6}, {4, 7}, {3, 7}, {2, 8}, {1, 8}};
  auto touches = [&](int x, int y) {
    for (const auto& [a, b] : kQuarter)
      if (wall(x + a, y + b) || wall(x - b, y + a) || wall(x - a, y - b) || wall(x + b, y - a)) return true;
    return false;
  };
  auto reached = [&](auto blocked) {
    std::vector<u8> seen(W * H, 0);
    std::vector<std::pair<int, int>> queue;
    auto go = [&](int x, int y) {
      if (x < 0 || y < 0 || x >= W || y >= H || seen[y * W + x] || blocked(x, y)) return;
      seen[y * W + x] = 1;
      queue.emplace_back(x, y);
    };
    go(145, 300 + kTop), go(308, 400 + kTop);  // the open table, and the plunger's lane
    while (!queue.empty()) {
      const auto [x, y] = queue.back();
      queue.pop_back();
      go(x - 1, y), go(x + 1, y), go(x, y - 1), go(x, y + 1);
    }
    return seen;
  };
  const auto theirs = reached([&](int x, int y) { return line[y * W + x] != 0; });
  const auto ours = reached(touches);
  // a few dots' difference at an edge is the ring's own roundness
  auto near = [&](const std::vector<u8>& space, int x, int y) {
    for (int dy = -3; dy <= 3; ++dy)
      for (int dx = -3; dx <= 3; ++dx)
        if (x + dx >= 0 && y + dy >= 0 && x + dx < W && y + dy < H && space[(y + dy) * W + x + dx]) return true;
    return false;
  };
  int through = 0, shut = 0;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      through += ours[y * W + x] && !near(theirs, x, y);
      // (where each flipper turns, which the map has no line for, the ball is kept off)
      const bool pivot = std::hypot(x - 72.0, y - 512.0) < 26 || std::hypot(x - 217.0, y - 512.0) < 26;
      shut += !pivot && theirs[y * W + x] && !near(ours, x, y);
    }
  std::printf("  through %d shut %d\n", through, shut);
  CHECK_EQ(through, 0);
  CHECK_EQ(shut, 0);
}

// Each one-way line stops a ball going its shut way and lets one by going the other.
TEST(dreams_one_way_lines_let_the_ball_by_one_way_only) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  const auto prg = file::readAll(test::gameDir() / "TABLE1.PRG");
  if (!dreams || !prg) return;
  const DreamsSpike spike = DreamsSpike::load(dreams);
  PartyLand e(*prg);
  spike.lay(e);
  CHECK_EQ(spike.gates().size(), 2u);

  auto wall = [&](int x, int y) {
    if (x < 0 || y < 0 || x >= 320 || y >= 576) return false;
    return (e.farB(e.S(at::wallsGround), static_cast<u16>(y * 40 + (x >> 3))) & (0x80 >> (x & 7))) != 0;
  };
  auto touches = [&](int x, int y) {
    constexpr std::pair<int, int> kQuarter[11] = {{8, 0}, {8, 1}, {8, 2}, {7, 3}, {7, 4}, {6, 5}, {5, 6}, {4, 7}, {3, 7}, {2, 8}, {1, 8}};
    for (const auto& [a, b] : kQuarter)
      if (wall(x + a, y + b) || wall(x - b, y + a) || wall(x - a, y - b) || wall(x + b, y - a)) return true;
    return false;
  };
  // a ball's middle carried straight through a line's own middle: whether it meets a wall
  auto stopped = [&](const DreamsSpike::Gate& g, float way) {
    // from far off, so that the gate starts open
    e.W(at::ballX) = 150;
    e.W(at::ballY) = 400;
    e.beforeProbe();
    for (float t = -12; t <= 6; t += 0.5f) {
      const int x = static_cast<int>(std::lround((g.x0 + g.x1) / 2 + way * g.nx * t));
      const int y = static_cast<int>(std::lround((g.y0 + g.y1) / 2 + way * g.ny * t));
      e.W(at::ballX) = static_cast<u16>(x - 7);
      e.W(at::ballY) = static_cast<u16>(y - 7);
      e.beforeProbe();
      if (touches(x, y)) return true;
    }
    return false;
  };
  for (const auto& g : spike.gates()) {
    CHECK(stopped(g, 1));
    CHECK(!stopped(g, -1));
  }
}

// Steel Wheel's rails between the inlanes and outlanes are narrower than the ball, and it must
// not get through them.
TEST(dreams_narrow_rails_are_solid) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  const auto prg = file::readAll(test::gameDir() / "TABLE1.PRG");
  if (!dreams || !prg) return;
  const DreamsSpike spike = DreamsSpike::load(dreams, 1);
  PartyLand e(*prg);
  spike.lay(e);
  for (const auto& [from, to] : {std::pair{16, 27}, std::pair{269, 280}})
    for (int y = 440; y <= 475; ++y) {
      bool solid = false;
      for (int x = from; x <= to; ++x)
        solid = solid || (e.farB(e.S(at::wallsGround), static_cast<u16>(y * 40 + (x >> 3))) & (0x80 >> (x & 7))) != 0;
      CHECK(solid);
    }
}

// Whole games of each table by a player who flips and pulls the plunger at random: the rules
// score, balls are lost and the next served, and the game comes to its end.
TEST(dreams_games_score_and_come_to_an_end) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  const auto prg = file::readAll(test::gameDir() / "TABLE1.PRG");
  const auto module = file::readAll(test::gameDir() / "TABLE1.MOD");
  if (!dreams || !prg || !module) return;
  for (int table = 0; table < 2; ++table) {
    const DreamsSpike spike = DreamsSpike::load(dreams, table);
    int ended = 0;
    long long best = 0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
      TableGame::Setup setup;
      setup.dreams = &spike;
      setup.picture = false;
      setup.seed = seed;
      TableGame game(*prg, *module, 0, setup);
      std::mt19937 rng(seed);
      for (int i = 0; i < 120; ++i) game.frame(), game.noSound();
      game.key(Key::F1, true);
      game.frame();
      game.key(Key::F1, false);
      bool began = false;
      for (int frame = 0; frame < 60 * 60 * 20; ++frame) {
        if (frame % 90 == 0) game.key(Key::ArrowDown, true);
        if (frame % 90 == 45) game.key(Key::ArrowDown, false);
        if (rng() % 12 == 0) game.key(Key::ShiftLeft, rng() & 1);
        if (rng() % 12 == 0) game.key(Key::ShiftRight, rng() & 1);
        if (frame % 600 == 599) game.key(Key::Space, true);  // and nudges, now and then
        if (frame % 600 == 2) game.key(Key::Space, false);
        game.frame();
        game.noSound();
        began = began || !game.waiting();
        // (over: back to waiting, or a score good enough to sign)
        if (began && (game.waiting() || game.askingName() || !game.recording().games.empty())) {
          ++ended;
          break;
        }
      }
      long long score = 0;
      for (const u8 digit : game.score(0).digits) score = score * 10 + digit;
      std::printf("  seed %u: score %lld, ball %d, failure '%s'\n", seed, score, game.ball(), game.failure().c_str());
      CHECK(game.failure().empty());
      best = std::max(best, score);
    }
    CHECK_EQ(ended, 4);
    CHECK(best > 0);
  }
}
