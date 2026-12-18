// Pinball Dreams' tables on this engine. The ball and the rules are PD.EXE's by the referee
// (tools/oracle/dreams.cpp); these see that the engine and they work together.
// Needs TABLE1.PRG and TABLE1.MOD (GameDir.h) and Pinball Dreams' files (ENCORE_DREAMS);
// skipped without them.
#include <algorithm>
#include <cstdlib>
#include <random>
#include <utility>

#include "GameDir.h"
#include "Test.h"
#include "core/File.h"
#include "engine/dreams/DreamsData.h"
#include "engine/game/TableGame.h"
#include "engine/table/Engine.h"

using namespace encore;

// Where a flipper turns about comes from PD.EXE's pictures of it (it has no axis of its own).
// Ignition's and Steel Wheel's were checked in play; Beat Box, Steel Wheel and Nightmare share the
// same pictures at the same places.
TEST(dreams_flippers_turn_about_where_their_pictures_say) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  if (!dreams) return;
  for (int table = 0; table < 4; ++table) {
    const DreamsData data = DreamsData::load(dreams, table);
    const auto left = data.flipperAxis(0), right = data.flipperAxis(1);
    std::printf("  table %d: left %d,%d right %d,%d\n", table + 1, left[0], left[1], right[0], right[1]);
    CHECK_EQ(left[0], table == 0 ? 89 : 92);
    CHECK_EQ(right[0], table == 0 ? 200 : 204);
    CHECK_EQ(left[1], table == 0 ? 460 : 471);
    CHECK_EQ(right[1], table == 0 ? 460 : 471);
  }
}

// A ball served and sent off with the plunger gets out of its lane and up the table.
TEST(dreams_plunger_sends_the_ball_into_play) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  const auto prg = file::readAll(test::gameDir() / "TABLE1.PRG");
  const auto module = file::readAll(test::gameDir() / "TABLE1.MOD");
  if (!dreams || !prg || !module) return;
  for (int table = 0; table < 4; ++table) {
    const DreamsData data = DreamsData::load(dreams, table);
    TableGame::Setup setup;
    setup.dreams = &data;
    setup.picture = false;
    TableGame game(*prg, *module, 0, setup);
    const auto run = [&](int frames) {
      for (int i = 0; i < frames; ++i) game.frame(), game.noSound();
    };
    run(120);
    game.key(Key::F1, true);
    run(1);
    game.key(Key::F1, false);
    run(400);
    const auto ball = [&] { return std::pair<int, int>{game.engine().W(at::ballX).s(), game.engine().W(at::ballY).s()}; };
    const auto served = ball();
    game.key(Key::ArrowDown, true);
    run(60);
    game.key(Key::ArrowDown, false);
    auto [leftmost, highest] = served;
    for (int i = 0; i < 900; ++i) {
      run(1);
      leftmost = std::min(leftmost, ball().first);
      highest = std::min(highest, ball().second);
    }
    std::printf("  table %d: served at %d,%d, got to x %d, y %d\n", table + 1, served.first, served.second, leftmost, highest);
    CHECK(game.failure().empty());
    CHECK(highest < 250);
    CHECK(leftmost < 250);
  }
}

// Whole games of each table by a player who flips and pulls the plunger at random: the rules
// score, balls are lost and the next served, and the game comes to its end.
TEST(dreams_games_score_and_come_to_an_end) {
  const char* dreams = std::getenv("ENCORE_DREAMS");
  const auto prg = file::readAll(test::gameDir() / "TABLE1.PRG");
  const auto module = file::readAll(test::gameDir() / "TABLE1.MOD");
  if (!dreams || !prg || !module) return;
  for (int table = 0; table < 4; ++table) {
    const DreamsData data = DreamsData::load(dreams, table);
    int ended = 0;
    long long best = 0;
    Feel felt;  // all that the hands were told, over the games
    // (Nightmare's bumpers are high up: a player at random reaches them in a dozen games, not in four)
    const unsigned games = table == 3 ? 12 : 4;
    for (unsigned seed = 1; seed <= games; ++seed) {
      TableGame::Setup setup;
      setup.dreams = &data;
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
        const Feel now = game.takeFeel();
        felt.bumper |= now.bumper, felt.sling |= now.sling, felt.flipper |= now.flipper;
        felt.launch |= now.launch, felt.nudge |= now.nudge, felt.drain |= now.drain;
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
    CHECK_EQ(ended, static_cast<int>(games));
    CHECK(best > 0);
    // the controller shakes for all of it, not only for the flippers
    std::printf("  felt: bumper %d sling %d flipper %d launch %d nudge %d drain %d\n", felt.bumper, felt.sling, felt.flipper, felt.launch, felt.nudge, felt.drain);
    CHECK(felt.bumper);
    CHECK(felt.sling);
    CHECK(felt.flipper);
    CHECK(felt.launch);
    CHECK(felt.nudge);
    CHECK(felt.drain);
  }
}
