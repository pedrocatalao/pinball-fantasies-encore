#pragma once
#include <SDL3/SDL.h>

#include <string>

namespace encore {

/// SDL3 window with an OpenGL 4.1 core context.
class Window {
 public:
  Window() = default;
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  bool create(const std::string& title, int width, int height);
  void swap();
  void setFullscreen(bool on);
  bool fullscreen() const { return fullscreen_; }
  /// While a ball is in play the keys go to the game, in a window too (see setFullscreen).
  void setPlaying(bool on);
  /// The pointer out of the way over the game (nothing in it is played with the mouse), or back.
  void hidePointer(bool hide);
  void drawableSize(int& w, int& h) const;
  /// How many of the screen's refreshes each of the game's sixty frames a second is shown for
  /// (1 at 60 Hz, 2 at 120 and so on, 59.94 Hz counting as 60), or 0 where they do not divide
  /// (75 or 144 Hz), are not known, or are not waited for. Read again each time, so a window
  /// moved to another screen, or a screen set to another rate, is followed.
  int refreshesPerFrame();
  SDL_Window* handle() const { return window_; }

 private:
  SDL_Window* window_ = nullptr;
  SDL_GLContext context_ = nullptr;
  bool fullscreen_ = false;
  int interval_ = 0;   ///< what waiting for the refresh came to (SDL_GL_GetSwapInterval)
  float hz_ = -1;      ///< the screen's refresh rate when last read, and what it came to:
  int perFrame_ = 0;
  bool variable_ = false;  ///< fullscreen at the screen's variable rate (macUseVariableRate)
  bool playing_ = false;
};

}  // namespace encore
