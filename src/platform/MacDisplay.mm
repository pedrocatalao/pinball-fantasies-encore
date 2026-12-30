#include "platform/MacDisplay.h"

#import <AppKit/AppKit.h>

#include <cstdio>
#include <string>

#include "core/Log.h"

namespace encore {

namespace {
CGDirectDisplayID changed = 0;      ///< the screen whose mode was changed,
CGDisplayModeRef before = nullptr;  ///< and its mode before

/// A screen refreshing as frames come: between its quickest and its slowest refresh.
bool variable(NSScreen* screen) {
  if (@available(macOS 12.0, *)) return screen.maximumRefreshInterval > screen.minimumRefreshInterval + 1e-4;
  return false;
}

std::string rates(NSScreen* screen) {
  if (@available(macOS 12.0, *)) {
    char s[48];
    std::snprintf(s, sizeof s, "%.0f to %.0f Hz", 1.0 / screen.maximumRefreshInterval, 1.0 / screen.minimumRefreshInterval);
    return s;
  }
  return "not known";
}

bool sameShape(CGDisplayModeRef a, CGDisplayModeRef b) {
  return CGDisplayModeGetPixelWidth(a) == CGDisplayModeGetPixelWidth(b) &&
         CGDisplayModeGetPixelHeight(a) == CGDisplayModeGetPixelHeight(b) &&
         CGDisplayModeGetWidth(a) == CGDisplayModeGetWidth(b) && CGDisplayModeGetHeight(a) == CGDisplayModeGetHeight(b) &&
         CGDisplayModeGetRefreshRate(a) == CGDisplayModeGetRefreshRate(b);
}
}  // namespace

bool macUseVariableRate(SDL_Window* window) {
  NSWindow* w = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                            SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
  NSScreen* screen = w.screen;
  if (!screen) return false;
  if (variable(screen)) return true;
  const CGDirectDisplayID display = [screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
  CGDisplayModeRef now = CGDisplayCopyDisplayMode(display);
  if (!now) return false;
  NSDictionary* options = @{(__bridge NSString*)kCGDisplayShowDuplicateLowResolutionModes : @YES};
  NSArray* modes = CFBridgingRelease(CGDisplayCopyAllDisplayModes(display, (__bridge CFDictionaryRef)options));
  for (id m in modes) {
    CGDisplayModeRef mode = (__bridge CGDisplayModeRef)m;
    if (CGDisplayModeGetIODisplayModeID(mode) == CGDisplayModeGetIODisplayModeID(now) || !sameShape(mode, now)) continue;
    if (CGDisplaySetDisplayMode(display, mode, nullptr) != kCGErrorSuccess) continue;
    log::info("fullscreen: the screen's mode " + std::to_string(CGDisplayModeGetIODisplayModeID(mode)) + " tried, " + rates(screen));
    if (variable(screen)) {
      changed = display;
      before = now;
      log::info("fullscreen at the screen's variable rate, rather than its fixed one");
      return true;
    }
    CGDisplaySetDisplayMode(display, now, nullptr);
  }
  CGDisplayModeRelease(now);
  log::info("fullscreen: the screen has no variable rate to use (" + rates(screen) + ")");
  return false;
}

void macRestoreRate() {
  if (!before) return;
  CGDisplaySetDisplayMode(changed, before, nullptr);
  CGDisplayModeRelease(before);
  before = nullptr;
}

}  // namespace encore
