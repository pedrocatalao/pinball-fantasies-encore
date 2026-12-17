#pragma once
// What a controller's motors do for what happens on a table. The table only reports it (Feel);
// nothing here goes back to it, so a game plays and replays the same with or without.
#include <optional>
#include <vector>

#include "core/Types.h"
#include "game/Config.h"

namespace encore {

/// What happened on the table in a frame or more, for the hands.
struct Feel {
  bool bumper = false;
  bool sling = false;
  bool flipper = false;
  u8 launch = 0;  ///< how far the plunger had been pulled, 1 to 32, when it sent a ball off
  bool nudge = false;
  bool tilt = false;
  bool drain = false;
  bool operator==(const Feel&) const = default;
};

/// The two motors (0 to 0xffff) and how long they are to run for, unless told otherwise first.
struct Motors {
  u16 low = 0, high = 0;
  u32 ms = 0;
  bool operator==(const Motors&) const = default;
};

/// The pulses still running. A controller only ever does what it was last told, so they are
/// added up here (the strongest of each motor) rather than sent one over another.
class RumbleMixer {
 public:
  void add(const Feel& feel, const Options& options, u64 now);
  /// What the motors should now be told, when that has changed since it was last asked.
  std::optional<Motors> update(u64 now);
  /// Everything stopped (paused, left the table).
  void clear() { pulses_.clear(); }

 private:
  struct Pulse {
    u16 low, high;
    u64 end;
  };
  std::vector<Pulse> pulses_;
  u16 low_ = 0, high_ = 0;  ///< as last told
  u64 end_ = 0;             ///< and until when
  u64 nudgeReady_ = 0;
};

}  // namespace encore
