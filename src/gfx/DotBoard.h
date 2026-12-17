#pragma once
// The two dot boards that stand beside a table: its own dot display turned on its side, and
// opposite it the score and the ball, upright, in larger letters of the same dots. One cell
// here is one dot.
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "core/Bcd.h"
#include "core/Types.h"

namespace encore {

/// What the board says under the display. No players: a table nobody has started a game on.
struct BoardGame {
  static constexpr int kMaxPlayers = 8;
  int players = 0;
  int player = 1;  ///< from 1
  int ball = 1;    ///< from 1
  int balls = 5;
  std::array<Bcd, kMaxPlayers> scores{};
};

struct DotBoard {
  static constexpr int kDisplayWide = 160, kDisplayHigh = 16;
  int width = 0, height = 0;
  std::vector<Rgb> dots;  ///< rows from the top
};

/// The turned display's board and the numbers', in dots, a dot of margin round the first.
constexpr int kTurnedWide = DotBoard::kDisplayHigh + 2, kTurnedHigh = DotBoard::kDisplayWide + 2;
constexpr int kNumbersWide = 40;

namespace board {

/// Five dots by seven, a row to a byte, the left dot the highest of the five bits.
inline std::array<u8, 7> glyph(char c) {
  switch (c) {
    case '0': return {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e};
    case '1': return {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e};
    case '2': return {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f};
    case '3': return {0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e};
    case '4': return {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02};
    case '5': return {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e};
    case '6': return {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e};
    case '7': return {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08};
    case '8': return {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e};
    case '9': return {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c};
    case 'A': return {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11};
    case 'B': return {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e};
    case 'C': return {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e};
    case 'E': return {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f};
    case 'F': return {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10};
    case 'K': return {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11};
    case 'L': return {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f};
    case 'M': return {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11};
    case 'O': return {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e};
    case 'P': return {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10};
    case 'R': return {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11};
    case 'S': return {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e};
    case 'Y': return {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04};
    case '>': return {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08};
    default: return {};
  }
}

/// A score's thousands apart, the highest first: 12450000 is "12", "450", "000".
inline std::vector<std::string> groups(const Bcd& score) {
  std::vector<std::string> out{""};
  const std::size_t first = std::min(score.leadingZeros(), Bcd::kDigits - 1);
  for (std::size_t i = first; i < Bcd::kDigits; ++i) {
    if (i > first && (Bcd::kDigits - i) % 3 == 0) out.emplace_back();
    out.back() += static_cast<char>('0' + score.digits[i]);
  }
  return out;
}

/// A score in four letters at the most, for the players waiting: 950, 45K, 12M, 3B.
inline std::string brief(const Bcd& score) {
  const std::vector<std::string> g = groups(score);
  static constexpr const char* kUnit[] = {"", "K", "M", "B"};
  return g.front() + kUnit[g.size() - 1];
}

inline int textWidth(std::string_view s, int size) {
  return s.empty() ? 0 : (static_cast<int>(s.size()) * 6 - 1) * size;
}

inline void write(DotBoard& b, int x, int y, std::string_view s, int size, Rgb colour) {
  for (std::size_t n = 0; n < s.size(); ++n) {
    const auto rows = glyph(s[n]);
    for (int r = 0; r < 7 * size; ++r)
      for (int i = 0; i < 5 * size; ++i) {
        const int px = x + static_cast<int>(n) * 6 * size + i, py = y + r;
        if ((rows[static_cast<std::size_t>(r / size)] & (0x10 >> (i / size))) && px >= 0 && px < b.width && py >= 0 && py < b.height)
          b.dots[static_cast<std::size_t>(py * b.width + px)] = colour;
      }
  }
}

}  // namespace board

/// `display`: the dots of the table's display as they are now, 160 by 16, rows from the top.
/// Turned to stand left of the table it reads upwards, its tops to the left; right of it
/// downwards, its tops to the right.
inline DotBoard turnedBoard(const std::vector<Rgb>& display, bool left, Rgb unlit) {
  DotBoard b;
  b.width = kTurnedWide;
  b.height = kTurnedHigh;
  b.dots.assign(static_cast<std::size_t>(b.width * b.height), unlit);
  if (display.size() != static_cast<std::size_t>(DotBoard::kDisplayWide * DotBoard::kDisplayHigh)) return b;
  for (int y = 0; y < DotBoard::kDisplayHigh; ++y)
    for (int x = 0; x < DotBoard::kDisplayWide; ++x) {
      const int column = left ? y : DotBoard::kDisplayHigh - 1 - y;
      const int row = left ? DotBoard::kDisplayWide - 1 - x : x;
      b.dots[static_cast<std::size_t>((row + 1) * b.width + column + 1)] =
          display[static_cast<std::size_t>(y * DotBoard::kDisplayWide + x)];
    }
  return b;
}

/// The score in thousands one under another, the ball, and with more players than one whose
/// turn it is and what the others have. Its height depends only on how many play.
inline DotBoard numbersBoard(const BoardGame& game, Rgb lit, Rgb unlit) {
  constexpr int kSmall = 7, kBig = 14, kLine = 2, kBlock = 6;
  // (room for three groups of digits; a fourth, past a billion, closes up what is below)
  constexpr int kScore = 3 * kBig + 2 * kLine;
  const int players = std::clamp(game.players, 0, BoardGame::kMaxPlayers);
  int rows = 1 + kSmall + kLine * 2 + kScore + kBlock + kSmall + kLine + kBig + kLine + kSmall + 1;
  if (players > 1) rows += kBlock + kSmall + kLine + kBig + kBlock + (players - 1) * (kSmall + kLine) - kLine;
  DotBoard b;
  b.width = kNumbersWide;
  b.height = rows;
  b.dots.assign(static_cast<std::size_t>(b.width * b.height), unlit);
  if (players == 0) return b;

  const auto centred = [&](int y, const std::string& s, int size) {
    board::write(b, (b.width - board::textWidth(s, size)) / 2, y, s, size, lit);
  };
  const int player = std::clamp(game.player, 1, players);
  int y = 1;
  centred(y, "SCORE", 1);
  y += kSmall + kLine * 2;
  const std::vector<std::string> score = board::groups(game.scores[static_cast<std::size_t>(player - 1)]);
  const int right = (b.width + board::textWidth("000", 2)) / 2;  // (lined up on the right)
  int at = y;
  for (const std::string& group : score) {
    board::write(b, right - board::textWidth(group, 2), at, group, 2, lit);
    at += kBig + kLine;
  }
  y += std::max(kScore, at - y - kLine) + kBlock;
  centred(y, "BALL", 1);
  y += kSmall + kLine;
  centred(y, std::to_string(std::clamp(game.ball, 1, std::max(game.balls, 1))), 2);
  y += kBig + kLine;
  centred(y, "OF " + std::to_string(game.balls), 1);
  y += kSmall + kBlock;
  if (players == 1) return b;
  centred(y, "PLAYER", 1);
  y += kSmall + kLine;
  centred(y, std::to_string(player), 2);
  y += kBig + kBlock;
  for (int p = 0; p < players; ++p) {
    if (p + 1 == player) continue;
    centred(y, "P" + std::to_string(p + 1) + " " + board::brief(game.scores[static_cast<std::size_t>(p)]), 1);
    y += kSmall + kLine;
  }
  return b;
}

}  // namespace encore
