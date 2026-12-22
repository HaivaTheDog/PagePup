#pragma once

#include <cstdint>

#include "DogState.h"

// SD persistence for the dog companion.
//
// dog_state.bin / dog_state.bak: two-slot in-place saves (the policy
// TwoSlotFile.h uses for reading stats, sized for this larger payload). Each
// save overwrites the older slot; a torn write fails its CRC and the other
// slot, one save older, is read instead.
//   payload = header (magic u32, version u16, payload size u16) + DogState bytes
//   (version 1 files hold the shorter pre-achievement state and are upgraded on load)
//   trailer = u32 sequence + u32 CRC-32 of payload + sequence
//
// dog_cemetery.bin / dog_retired.bin: append-only arrays of MemorialRecord.
// A torn append leaves a partial trailing record, which is ignored.
//
// The state lives in one static object (no heap). Callers mutate state(),
// then markDirty(); saveIfDirty() is called on reader exit, sleep and after
// care actions so page turns never write to the SD card.
class DogStore {
 public:
  static constexpr const char* STATE_PATH = "/.crosspoint/dog_state.bin";
  static constexpr const char* STATE_BACKUP_PATH = "/.crosspoint/dog_state.bak";
  static constexpr const char* CEMETERY_PATH = "/.crosspoint/dog_cemetery.bin";
  static constexpr const char* RETIRED_PATH = "/.crosspoint/dog_retired.bin";
  // Append-only: the custom pet behind each Breed::Custom memorial.
  static constexpr const char* CUSTOM_MEMORIALS_PATH = "/.crosspoint/dog_custom_memorials.bin";
  static constexpr uint32_t MAGIC = 0x31474F44;  // "DOG1"
  // 2: achievement fields appended. 3 and 4: same layout, faster decay.
  // 5: hedgehogDue in what was tail padding (same size, same decay).
  // 6: stageReached in the last zero byte (same size, same decay).
  // 7: secondsPerPoint appended, so a build with another decay rate rescales.
  // 8: the custom pet (DogState::custom) appended.
  // 9: the page ledger appended (stretches of read pages per book); older
  //    saves start it empty.
  // Older versions are still read and their stats rescaled.
  static constexpr uint16_t VERSION = 9;

  static DogStore& instance();

  dog::DogState& state() { return state_; }
  const dog::DogState& state() const { return state_; }

  // Loads the newest valid slot. A missing or unreadable file leaves a fresh
  // (no dog) state. Returns true when a saved state was loaded.
  bool load();
  void markDirty() { dirty_ = true; }
  bool dirty() const { return dirty_; }
  bool saveIfDirty();
  bool save();

  // Appends to the cemetery or the Farmhouse depending on record.kind.
  bool appendMemorial(const dog::MemorialRecord& record);
  uint16_t memorialCount(dog::MemorialKind kind) const;
  // index 0 is the newest record.
  bool readMemorial(dog::MemorialKind kind, uint16_t index, dog::MemorialRecord& out) const;
  // The custom pet behind a Breed::Custom memorial; false (and `out` empty) when unknown.
  bool readCustomMemorial(const dog::MemorialRecord& record, dog::CustomPet& out) const;

  // Test hook: forget in-memory state.
  void resetForTest();

 private:
  DogStore() = default;
  void appendCustomMemorial(const dog::MemorialRecord& record);

  dog::DogState state_{};
  bool dirty_ = false;
};

#define DOG_STORE DogStore::instance()
