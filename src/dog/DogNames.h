#pragma once

#include <cstdint>

// Built-in adoption names. Names are proper nouns (content), so they are not
// routed through tr(). Indices are persisted: append only, never reorder.
namespace dog {

constexpr uint8_t kNameCount = 40;

// Returns the name for an index; out-of-range indices wrap.
const char* dogName(uint8_t index);

}  // namespace dog
