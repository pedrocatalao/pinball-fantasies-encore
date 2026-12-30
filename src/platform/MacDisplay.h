#pragma once
// macOS only: a screen's variable refresh rate, where it has one, while the game is fullscreen.
#include <SDL3/SDL.h>

namespace encore {

/// Fullscreen on a screen of a fixed rate that the game's sixty frames a second do not divide
/// (75 Hz, say): its variable rate instead, where it has one, so that it refreshes as each
/// frame comes. macOS shows such a rate as a second mode of the same size and the same top
/// rate, and says which is variable only once it is in use; so each twin is tried in turn, and
/// kept only if the screen then is. True if the screen is variable now.
bool macUseVariableRate(SDL_Window* window);
/// The screen's own mode again, if macUseVariableRate changed it. (Quitting puts it back too.)
void macRestoreRate();

}  // namespace encore
