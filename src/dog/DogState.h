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

// A drop-in pet made by anyone: the folder /dog/pets/<id>/ plus the words from
// its pet.txt, copied in at adoption so render never reads the SD card and the
// pet keeps its names if the folder is later removed. All NUL-terminated.
struct CustomPet {
  char id[12];       // folder name
  char species[16];  // "Cat"
  char young[16];    // what the baby stage is called ("Kitten"); empty = "Puppy <species>"
  char name[16];     // a fixed name; empty = a name from the usual list
};

// Everything that is persisted to /.crosspoint/dog_state.bin. Kept trivially
// copyable with fixed-size arrays (no heap): about 900 bytes, held once as a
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

  // --- Achievements (save version 2; appended so a version 1 file is a prefix) ---
  uint32_t earned;         // this pet's shelf, Achievement bits (lost on death/retirement)
  uint32_t everEarned;     // earned by any pet: the shelf shows these as shadows
  uint32_t unseen;         // earned by this pet since the shelf was last opened
  uint32_t wellFedSince;   // when hunger was last refilled from empty; 0 = not counting
  uint32_t sitterStart;    // when the pet sitter took over; 0 = sitter off
  uint32_t lastReadDay;    // local day number of the last credited page; 0 = none
  uint16_t booksFinished;  // with this pet
  uint16_t streakDays;     // local days in a row ending at lastReadDay
  uint16_t pagesToday;     // credited pages on lastReadDay

  // --- Save version 5: uses what was tail padding, so the size is unchanged ---
  // Set when a pet leaves with every achievement: the next adoption is a hedgehog.
  uint8_t hedgehogDue;
  // --- Save version 6: was a zero byte ---
  // The furthest Stage this pet reached, so changing the growth thresholds never
  // turns a grown pet back into a puppy.
  uint8_t stageReached;

  // --- Save version 7: appended ---
  // The decay rate the stat seconds were saved at. Loading at another rate
  // (a retuned build) rescales them so the pet keeps the same points.
  uint32_t secondsPerPoint;

  // --- Save version 8: appended ---
  // Set while breed is Breed::Custom. Kept after the pet leaves (until the next
  // adoption) so its memorial and goodbye notice can still name it.
  CustomPet custom;
};

static_assert(std::is_trivially_copyable_v<DogState>, "DogState is persisted as raw bytes");

enum class MemorialKind : uint8_t { Deceased = 0, Retired = 1 };

// One Cemetery or Farmhouse record.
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
