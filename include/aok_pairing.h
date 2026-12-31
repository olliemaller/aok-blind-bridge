// Pairing a motor to the bridge's own remote ID. Header-only and free of Arduino so the
// host tests can check it.
#pragma once

#include <cstdint>

namespace aok {

// The bridge's own remote ID: not the hand remote's, not 0, and not one the bridge
// follows (`taken`). It starts from a fixed offset, so the same remote gets the same ID.
template <class Taken>
inline uint8_t pickOwnId(uint8_t remoteId, Taken taken) {
  uint8_t id = static_cast<uint8_t>(remoteId + 0x5A);
  while (id == remoteId || id == 0 || taken(id)) id++;
  return id;
}

// The own ID's prefix and button codes are copied from the hand remote when pairing starts,
// but only while no motor uses them yet: once one does, learning a new hand remote must not
// change what the bridge sends to it.
inline bool takeNewOwnIdentity(uint16_t ownMask) { return ownMask == 0; }

}  // namespace aok
