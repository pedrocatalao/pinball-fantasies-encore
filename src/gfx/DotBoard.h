#pragma once
// The two dot boards that stand beside a table: its own dot display turned on its side, and
// opposite it the score and the ball, upright, in larger letters of the same dots. One cell
// here is one dot.
#include <algorithm>
#include <array>
#include <optional>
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
  std::optional<Bcd> toBeat;  ///< the lowest of the table's best scores above the player's; none once all are passed
  int bonusMultiplier = 1;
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
    case 'N': return {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11};
    case 'T': return {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04};
    case 'U': return {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e};
    case 'X': return {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11};
    case 'S': return {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e};
    case 'Y': return {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04};
    case '>': return {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08};
    default: return {};
  }
}

/// Digits three dots by five, a row to a byte, the left dot the highest of the three bits: for
/// the scores too long for the board in the full ones.
inline std::array<u8, 5> narrowDigit(char c) {
  switch (c) {
    case '0': return {7, 5, 5, 5, 7};
    case '1': return {2, 6, 2, 2, 7};
    case '2': return {7, 1, 7, 4, 7};
    case '3': return {7, 1, 7, 1, 7};
    case '4': return {5, 5, 7, 1, 1};
    case '5': return {7, 4, 7, 1, 7};
    case '6': return {7, 4, 7, 5, 7};
    case '7': return {7, 1, 1, 1, 1};
    case '8': return {7, 5, 7, 5, 7};
    case '9': return {7, 5, 7, 1, 7};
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

inline int narrowWidth(std::string_view s) { return s.empty() ? 0 : static_cast<int>(s.size()) * 4 - 1; }

inline void writeNarrow(DotBoard& b, int x, int y, std::string_view s, Rgb colour) {
  for (std::size_t n = 0; n < s.size(); ++n) {
    const auto rows = narrowDigit(s[n]);
    for (int r = 0; r < 5; ++r)
      for (int i = 0; i < 3; ++i) {
        const int px = x + static_cast<int>(n) * 4 + i, py = y + r;
        if ((rows[static_cast<std::size_t>(r)] & (4 >> i)) && px >= 0 && px < b.width && py >= 0 && py < b.height)
          b.dots[static_cast<std::size_t>(py * b.width + px)] = colour;
      }
  }
}

/// A score on one line at the largest size the board's width allows: the full digits twice
/// over, once, or the narrow ones (and past ten digits, those on two lines). `at` is the top
/// of `height` rows to centre it in; `maxSize` 1 keeps it from the double digits.
inline void writeScore(DotBoard& b, int at, int height, const Bcd& score, Rgb colour, int maxSize = 2) {
  const std::size_t first = std::min(score.leadingZeros(), Bcd::kDigits - 1);
  std::string digits;
  for (std::size_t i = first; i < Bcd::kDigits; ++i) digits += static_cast<char>('0' + score.digits[i]);
  for (int size = maxSize; size >= 1; --size)
    if (textWidth(digits, size) <= b.width) {
      write(b, (b.width - textWidth(digits, size)) / 2, at + (height - 7 * size) / 2, digits, size, colour);
      return;
    }
  if (narrowWidth(digits) <= b.width) {
    writeNarrow(b, (b.width - narrowWidth(digits)) / 2, at + (height - 5) / 2, digits, colour);
    return;
  }
  const std::string high = digits.substr(0, digits.size() / 2), low = digits.substr(digits.size() / 2);
  const int top = at + (height - 12) / 2;
  writeNarrow(b, (b.width - narrowWidth(high)) / 2, top, high, colour);
  writeNarrow(b, (b.width - narrowWidth(low)) / 2, top + 7, low, colour);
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

/// The score on one line, the best score still to pass, the bonus multiplier, the ball, and with more players than one whose
/// turn it is and what the others have. Its height depends only on how many play.
inline DotBoard numbersBoard(const BoardGame& game, Rgb lit, Rgb unlit) {
  constexpr int kSmall = 7, kBig = 14, kLine = 2, kBlock = 6;
  constexpr int kScore = kBig;  // (one line: its digits smaller the longer the score)
  const int players = std::clamp(game.players, 0, BoardGame::kMaxPlayers);
  int rows = 1 + kSmall + kLine * 2 + kScore + kBlock + (kSmall + kLine + kSmall + kBlock) + (kSmall + kLine + kBig + kBlock) + kSmall + kLine + kBig + kLine + kSmall + 1;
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
  board::writeScore(b, y, kScore, game.scores[static_cast<std::size_t>(player - 1)], lit);
  y += kScore + kBlock;
  // (the best score still to pass, or, once all are, that it is the top)
  centred(y, game.toBeat ? "BEAT" : "TOP", 1);
  y += kSmall + kLine;
  if (game.toBeat) board::writeScore(b, y, kSmall, *game.toBeat, lit, 1);
  y += kSmall + kBlock;
  centred(y, "BONUS", 1);
  y += kSmall + kLine;
  centred(y, "X" + std::to_string(std::clamp(game.bonusMultiplier, 1, 99)), 2);
  y += kBig + kBlock;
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
