#include "core/Rumble.h"

#include <algorithm>

namespace encore {

namespace {
/// A motor's share at this strength. Below about three tenths most motors do not turn, so
/// the lighter setting does not take a pulse under that.
u16 share(double value, RumbleStrength strength) {
  if (strength == RumbleStrength::Light) value = std::max(value * 0.6, std::min(value, 0.3));
  return static_cast<u16>(std::clamp(value, 0.0, 1.0) * 0xffff);
}
}  // namespace

// (the strengths and lengths follow Visual Pinball's, which were measured on real motors)
void RumbleMixer::add(const Feel& f, const Options& o, u64 now) {
  if (o.rumble == RumbleStrength::Off) return;
  auto pulse = [&](double low, double high, u32 ms) { pulses_.push_back({share(low, o.rumble), share(high, o.rumble), now + ms}); };
  if (o.rumbleBumpers) {
    if (f.bumper) pulse(0.60, 0.35, 150);
    if (f.sling) pulse(0.80, 0.50, 150);
  }
  if (o.rumbleFlippers && f.flipper) pulse(0.35, 0.20, 150);
  if (o.rumbleLaunch) {
    if (f.launch) {
      const double pull = 0.4 + 0.6 * std::min<int>(f.launch, 32) / 32.0;
      pulse(0.90 * pull, 0.60 * pull, 250);
    }
    if (f.drain) pulse(0.45, 0.0, 400);
  }
  if (o.rumbleNudge) {
    if (f.tilt) pulse(1.0, 0.70, 500);
    else if (f.nudge && now >= nudgeReady_) {
      pulse(0.70, 0.30, 80);
      nudgeReady_ = now + 200;
    }
  }
}

std::optional<Motors> RumbleMixer::update(u64 now) {
  std::erase_if(pulses_, [&](const Pulse& p) { return p.end <= now; });
  u16 low = 0, high = 0;
  for (const Pulse& p : pulses_) low = std::max(low, p.low), high = std::max(high, p.high);
  // how long that holds: until the first of the pulses that make it up runs out
  u64 end = 0;
  for (const Pulse& p : pulses_)
    if ((low && p.low == low) || (high && p.high == high)) end = end ? std::min(end, p.end) : p.end;
  if (low == low_ && high == high_ && end == end_) return std::nullopt;
  low_ = low, high_ = high, end_ = end;
  return Motors{low, high, end ? static_cast<u32>(end - now) : 0};
}

}  // namespace encore
