#pragma once
// Where a table's picture goes in the window with the dot boards beside it (DotBoard.h).
#include <algorithm>
#include <cmath>

#include "core/Types.h"
#include "gfx/DotBoard.h"

namespace encore {

/// The width of a table `tableRows` of the frame's rows high, as tall as the window.
inline int tableWidth(int frameW, int tableRows, double pixelAspect, int windowH) {
  return static_cast<int>(std::lround(frameW * pixelAspect * windowH / tableRows));
}

/// Whether there is room beside the table, as tall as the window and in its middle, for the
/// boards: on each side the turned display's width, the display as long as the window is high.
inline bool boardsFit(int windowW, int windowH, int frameW, int tableRows, double pixelAspect) {
  if (windowW <= 0 || windowH <= 0) return false;
  const int side = (windowW - tableWidth(frameW, tableRows, pixelAspect, windowH)) / 2;
  return side * kTurnedHigh >= windowH * kTurnedWide;
}

/// A side of the window, all of it dots, and how many of its pixels one of the board's dots
/// takes across and down; the board is in its middle and unlit dots go on to its edges.
struct BoardPlace {
  Rect side;
  double dotWide = 0, dotHigh = 0;
};

/// In the window's pixels, (0, 0) at its bottom left.
struct BesideRects {
  Rect table;
  BoardPlace display, numbers;
};

/// `numbersRows`: the numbers board's height in dots.
inline BesideRects besideRects(int frameW, int tableRows, double pixelAspect, int numbersRows, bool displayLeft,
                               int windowW, int windowH) {
  const int tableW = std::min(tableWidth(frameW, tableRows, pixelAspect, windowH), windowW);
  const int side = (windowW - tableW) / 2;
  BesideRects r;
  r.table = {side, 0, tableW, windowH};
  const Rect left{0, 0, side, windowH}, right{side + tableW, 0, windowW - side - tableW, windowH};
  // Dots square, on both sides. The display's as large as lets it be no longer than the window
  // is high and no wider than its side; the numbers' as large as their side allows, though no
  // more than twice that.
  // Neither board reaches the screen's top or bottom: the score is at the display's far end,
  // and against the very edge it is hard to read.
  constexpr int kEnd = 6;  // dots of the grid left clear at each end, besides the margin
  const double turned = std::min(static_cast<double>(windowH) / (kTurnedHigh + 2 * kEnd), static_cast<double>(side) / kTurnedWide);
  const double dot = std::max(std::min({side * 0.94 / kNumbersWide, static_cast<double>(windowH) / (numbersRows + 2 * kEnd),
                                        turned * 2}), 0.0);
  r.display = {displayLeft ? left : right, turned, turned};
  r.numbers = {displayLeft ? right : left, dot, dot};
  return r;
}

}  // namespace encore
