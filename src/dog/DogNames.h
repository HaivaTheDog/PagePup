#pragma once

#include <PagePupTuning.h>

#include <cstdint>

// Built-in adoption names. Names are proper nouns (content), so they are not
// routed through tr(). Indices are persisted: append only, never reorder.
namespace dog {

// The ordinary names any pet can roll.
constexpr uint8_t kNameCount = 40;
// Special names after the ordinary ones: the chameleon is always Reverie, and
// a Newfoundland or Husky sometimes gets Grim or Haiva. Zero is reserved for
// a future rare pet.
constexpr uint8_t kNameReverie = 40;
constexpr uint8_t kNameZero = 41;
constexpr uint8_t kNameGrim = 42;
constexpr uint8_t kNameHaiva = 43;
constexpr uint8_t kNameTableCount = 44;
// A Newfoundland is named Grim (a Husky Haiva) one roll in this many: 10%,
// against 2.5% for any one ordinary name.
constexpr uint32_t kSpecialNameOdds = tuning::kSpecialNameOdds;

// Returns the name for an index; out-of-range indices wrap.
const char* dogName(uint8_t index);

}  // namespace dog
