#pragma once
// How the music and the sounds are mixed (MusicDriver::setMixing, AUDIO MIX in the options).
#include "core/Types.h"

namespace encore {

/// What plays, and when, is the same every way; only how it sounds differs.
enum class Mixing : u8 {
  Balanced,  ///< this version's own: between the driver's and a smooth one
  Original,  ///< the 1994 driver's, as a Sound Blaster plays it
  Amiga,     ///< as an Amiga 500 plays the same music: its sound chip, its sides, its filter
};

/// The next one, as the options and the 0 key go through them.
inline Mixing nextMixing(Mixing m) {
  return m == Mixing::Balanced ? Mixing::Original : m == Mixing::Original ? Mixing::Amiga : Mixing::Balanced;
}

}  // namespace encore
