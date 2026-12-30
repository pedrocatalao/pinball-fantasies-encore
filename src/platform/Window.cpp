#include "platform/Window.h"

#include <cmath>

#include "core/Log.h"
#include "platform/AppIcon.h"
#ifdef __APPLE__
#include "platform/MacDisplay.h"
#include "platform/MacMenu.h"
#include "platform/MacPointer.h"
#endif

namespace encore {

namespace {
/// How many refreshes at this rate make one of sixty frames a second, within 3% (so that a
/// 59.94 Hz screen counts as 60); 0 where none do.
int refreshesPer60(float hz) {
  const int n = static_cast<int>(std::lround(hz / 60.0f));
  return n >= 1 && std::abs(hz - 60.0f * static_cast<float>(n)) <= 1.8f * static_cast<float>(n) ? n : 0;
}
}  // namespace

Window::~Window() {
  if (context_) SDL_GL_DestroyContext(context_);
  if (window_) SDL_DestroyWindow(window_);
}

bool Window::create(const std::string& title, int width, int height) {
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  window_ = SDL_CreateWindow(title.c_str(), width, height,
                             SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!window_) {
    log::error(std::string("SDL_CreateWindow: ") + SDL_GetError());
    return false;
  }
#ifndef __APPLE__
  // The window's icon, for the taskbar and the window list. Windows also carries one as a
  // resource for Explorer to show on the .exe; macOS takes it from the bundle, at every size,
  // which a 128-pixel one set here would replace in the Dock.
  if (SDL_Surface* icon = SDL_CreateSurfaceFrom(kAppIconSize, kAppIconSize, SDL_PIXELFORMAT_RGBA32,
                                                const_cast<std::uint8_t*>(kAppIcon), kAppIconSize * 4)) {
    SDL_SetWindowIcon(window_, icon);
    SDL_DestroySurface(icon);
  }
#else
  plainWindowMenu();
#endif
  context_ = SDL_GL_CreateContext(window_);
  if (!context_) {
    log::error(std::string("SDL_GL_CreateContext: ") + SDL_GetError());
    return false;
  }
  SDL_GL_MakeCurrent(window_, context_);
  // Each frame shown at the screen's refresh (vsync), or, where the driver will not, at the
  // refresh unless it is late (adaptive); a driver's own setting can still override either.
  // What it came to is said, with the screen's refresh rate, for when the scrolling stutters.
  if (!SDL_GL_SetSwapInterval(1) && !SDL_GL_SetSwapInterval(-1))
    log::error(std::string("the screen's refresh could not be waited for (vsync): ") + SDL_GetError());
  SDL_GL_GetSwapInterval(&interval_);
  log::info("vsync " + std::string(interval_ == 1 ? "on" : interval_ == -1 ? "adaptive" : "off"));
  return true;
}

int Window::refreshesPerFrame() {
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
  const float hz = mode ? mode->refresh_rate : 0.0f;
  if (hz == hz_) return perFrame_;
  hz_ = hz;
  perFrame_ = interval_ != 0 ? refreshesPer60(hz) : 0;
  const std::string at = "the screen at " + std::to_string(static_cast<int>(hz + 0.5f)) + " Hz";
  if (perFrame_ > 0)
    log::info(at + ": each of the game's frames shown for " + std::to_string(perFrame_) + " of its refreshes");
  else if (hz > 0 && interval_ != 0 && !variable_)
    // (a screen of a variable rate may say its highest, and be smooth all the same)
    log::info(at + ", which the game's 60 frames a second do not divide: the ball moves unevenly "
                   "unless it is set to 60 or 120 Hz, or to a variable rate");
  return perFrame_;
}

void Window::swap() { SDL_GL_SwapWindow(window_); }

void Window::setFullscreen(bool on) {
  fullscreen_ = on;
  // Fullscreen on a screen whose rate the game's 60 frames a second do not divide (75 or 144
  // Hz), the screen is set, while it lasts, to its fastest rate that they do at the same size
  // (60 or 120 Hz): otherwise every so often a frame is shown twice and the ball jerks. On any
  // other screen, or one with no such rate, it stays as the desktop has it.
  bool unevenAsItIs = false;
  if (on) {
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
    const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(display);
    const SDL_DisplayMode* best = nullptr;
    int count = 0;
    SDL_DisplayMode** modes = desktop && refreshesPer60(desktop->refresh_rate) == 0
                                  ? SDL_GetFullscreenDisplayModes(display, &count) : nullptr;
    for (int i = 0; i < count; ++i)
      if (modes[i]->w == desktop->w && modes[i]->h == desktop->h && modes[i]->pixel_density == desktop->pixel_density &&
          refreshesPer60(modes[i]->refresh_rate) > 0 && (!best || modes[i]->refresh_rate > best->refresh_rate))
        best = modes[i];
    unevenAsItIs = desktop && refreshesPer60(desktop->refresh_rate) == 0 && !best;
    SDL_SetWindowFullscreenMode(window_, best);
    if (best)
      log::info("fullscreen at " + std::to_string(static_cast<int>(best->refresh_rate + 0.5f)) + " Hz rather than the desktop's " +
                std::to_string(static_cast<int>(desktop->refresh_rate + 0.5f)));
    SDL_free(modes);
  }
  SDL_SetWindowFullscreen(window_, on);
#ifdef __APPLE__
  // with no rate of the same size that divides the frames, the screen's variable one, if any
  variable_ = unevenAsItIs && macUseVariableRate(window_);
  if (!on) macRestoreRate();
#else
  (void)unevenAsItIs;
#endif
  // Fullscreen, the keys go to the game rather than to the system: no window switching on
  // Alt-Tab, no menu on the Windows or Super key. Alt-Tab still works, so nobody is trapped,
  // and in a window the system keeps its shortcuts, where the player expects them, but while
  // a ball is in play.
  SDL_SetWindowKeyboardGrab(window_, on || playing_);
  // Fullscreen there is nothing else on the screen for the pointer to do.
  if (on) hidePointer(true);
}

void Window::setPlaying(bool on) {
  if (on == playing_) return;
  playing_ = on;
  SDL_SetWindowKeyboardGrab(window_, fullscreen_ || on);
}

void Window::hidePointer(bool hide) {
#ifdef __APPLE__
  macHidePointer(hide);
#else
  if (hide)
    SDL_HideCursor();
  else
    SDL_ShowCursor();
#endif
}

void Window::drawableSize(int& w, int& h) const { SDL_GetWindowSizeInPixels(window_, &w, &h); }

}  // namespace encore
