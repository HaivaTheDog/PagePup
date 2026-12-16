#pragma once

#include <cstdint>
#include <type_traits>

#include "DogTypes.h"

namespace dog {

// Furthest-credited position for one book. `nextUncredited` is the first
// position key that has not earned a biscuit yet (0 = nothing credited).
struct BookProgress {
  uint32_t bookHash;
  uint32_t nextUncredited;
};

// Everything that is persisted to /.crosspoint/dog_state.bin. Kept trivially
// copyable with fixed-size arrays (no heap): roughly 1.1 KB, held once as a
// static singleton by the store.
struct DogState {
  // --- Active dog (wiped on death/retirement) ---
  bool hasDog;
  bool sitter;
  // Set when the clock could not be trusted at a state change; the next
  // trusted tick only resyncs lastTickTime instead of applying decay.
  bool needsResync;
  Breed breed;
  uint8_t nameIndex;
  uint32_t birthTime;
  uint32_t lastTickTime;
  uint32_t lastPetTime;  // 0 = never petted
  uint32_t hungerSeconds;
  uint32_t happinessSeconds;
  uint32_t starvingSeconds;        // continuous time at 0 hunger
  uint32_t totalPages;             // pages credited with this dog (growth)
  uint32_t itemPages[kItemCount];  // pages read while each item was equipped

  // --- Owner inventory (lost on death, kept on retirement) ---
  uint16_t biscuits;
  Item equipped[kSlotCount];
  Item backpack[kBackpackSize];
  Item pendingItem;  // loot waiting for a decision because the backpack was full

  // --- Book ledgers (kept across dogs) ---
  BookProgress progress[kProgressCap];
  uint8_t progressCount;
  uint8_t progressNext;
  uint32_t paidBooks[kPaidBooksCap];
  uint8_t paidCount;
  uint8_t paidNext;
};

static_assert(std::is_trivially_copyable_v<DogState>, "DogState is persisted as raw bytes");

enum class MemorialKind : uint8_t { Deceased = 0, Retired = 1 };

// One Cemetery or Good Dogs record.
struct MemorialRecord {
  MemorialKind kind;
  Breed breed;
  uint8_t nameIndex;
  Stage finalStage;
  Item favoriteItem;
  uint16_t daysLived;
  uint32_t totalPages;
  uint32_t endTime;
};

static_assert(std::is_trivially_copyable_v<MemorialRecord>, "MemorialRecord is persisted as raw bytes");

}  // namespace dog
