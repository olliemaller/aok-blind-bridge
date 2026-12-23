// Which channels a command leaves alone, because a blind on them is locked, retracted for wind or
// has its window open. Header-only and free of Arduino so the host tests can check it.
#pragma once

#include <cstdint>

namespace aok {

// A lock and the wind stop every move, an open window only stops closing.
inline bool isHeld(bool locked, bool wind, bool windowOpen, bool closing) { return locked || wind || (windowOpen && closing); }

// The channels of a frame that a held blind takes out of it. Moving one blind of a locked group is
// fine (only the group is locked), so a frame for just some of the held blind's channels keeps them.
inline uint16_t heldPart(uint16_t frame, uint16_t blind) {
  const bool partOfBlind = frame != blind && !(frame & ~blind);
  return partOfBlind ? 0 : static_cast<uint16_t>(frame & blind);
}

}  // namespace aok
