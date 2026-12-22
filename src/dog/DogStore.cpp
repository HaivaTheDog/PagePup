#include "DogStore.h"

#include <HalStorage.h>
#include <Logging.h>

#include <cstddef>
#include <cstring>

#include "DogNames.h"
#include "activities/reader/ProgressRecord.h"
#include "util/InPlaceFileWrite.h"

namespace {

constexpr const char* TAG = "DOG";
constexpr size_t HEADER_BYTES = 8;
constexpr size_t TRAILER_BYTES = 8;
constexpr size_t PAYLOAD_BYTES = HEADER_BYTES + sizeof(dog::DogState);
constexpr size_t FILE_BYTES = PAYLOAD_BYTES + TRAILER_BYTES;
static_assert(PAYLOAD_BYTES <= 0xFFFF, "payload size is stored as u16");
// Versions 2 to 6 end after stageReached; version 7 appends secondsPerPoint.
constexpr size_t STATE_BYTES_V6 = offsetof(dog::DogState, stageReached) + 1;
static_assert(offsetof(dog::DogState, secondsPerPoint) == STATE_BYTES_V6, "secondsPerPoint must follow stageReached");
constexpr size_t PAYLOAD_BYTES_V6 = HEADER_BYTES + STATE_BYTES_V6;
constexpr size_t FILE_BYTES_V6 = PAYLOAD_BYTES_V6 + TRAILER_BYTES;
// Version 7 ends after secondsPerPoint; version 8 appends the custom pet.
constexpr size_t STATE_BYTES_V7 = offsetof(dog::DogState, custom);
static_assert(STATE_BYTES_V7 == STATE_BYTES_V6 + 4, "custom must follow secondsPerPoint");
constexpr size_t PAYLOAD_BYTES_V7 = HEADER_BYTES + STATE_BYTES_V7;
constexpr size_t FILE_BYTES_V7 = PAYLOAD_BYTES_V7 + TRAILER_BYTES;
// Version 8 ends after the custom pet; version 9 appends the page ledger.
constexpr size_t STATE_BYTES_V8 = offsetof(dog::DogState, ledger);
static_assert(STATE_BYTES_V8 == STATE_BYTES_V7 + sizeof(dog::CustomPet), "ledger must follow custom");
static_assert(STATE_BYTES_V8 % 4 == 0, "the ledger's u32 fields need no padding before them");
static_assert(sizeof(dog::DogState) ==
                  (STATE_BYTES_V8 + sizeof(dog::DogState::ledger) + 2 + 3) / 4 * 4,  // + count, next, tail padding
              "DogState gained unexpected padding");
constexpr size_t PAYLOAD_BYTES_V8 = HEADER_BYTES + STATE_BYTES_V8;
constexpr size_t FILE_BYTES_V8 = PAYLOAD_BYTES_V8 + TRAILER_BYTES;

// Version 1 had no achievement fields. They were appended, so a version 1
// state is the prefix of DogState that ends where `earned` starts.
constexpr uint16_t VERSION_V1 = 1;
constexpr size_t STATE_BYTES_V1 = offsetof(dog::DogState, earned);
constexpr size_t PAYLOAD_BYTES_V1 = HEADER_BYTES + STATE_BYTES_V1;
constexpr size_t FILE_BYTES_V1 = PAYLOAD_BYTES_V1 + TRAILER_BYTES;
// The decay rate older versions saved at (version 7 stores its own). Returns 0
// for an unknown version.
uint32_t legacySecondsPerPoint(const uint16_t version) {
  switch (version) {
    case 1:
      return dog::kSecondsPerDay / 20;
    case 2:
      return dog::kSecondsPerDay / 50;
    case 3:
      return dog::kSecondsPerDay / 100;
    case 4:
    case 5:
    case 6:
      return dog::kSecondsPerDay / 150;
    default:
      return 0;
  }
}

// One file-sized scratch buffer, static so a save does not put ~1.2 KB on the
// main or render task stack. Only used on the main loop.
uint8_t gScratch[FILE_BYTES];

struct SlotInfo {
  bool valid = false;
  uint32_t seq = 0;
};

// Reads and validates one slot. When valid and `out` is given, copies the state.
SlotInfo readSlot(const char* path, dog::DogState* out) {
  SlotInfo info;
  if (!Storage.exists(path)) return info;
  HalFile file;
  if (!Storage.openFileForRead(TAG, path, file)) return info;
  const size_t size = file.fileSize();
  const bool v1 = size == FILE_BYTES_V1;
  const bool legacy = size == FILE_BYTES_V6;  // versions 2 to 6
  const bool v7 = size == FILE_BYTES_V7;
  const bool v8 = size == FILE_BYTES_V8;
  if (size != FILE_BYTES && !v1 && !legacy && !v7 && !v8) {
    LOG_ERR(TAG, "%s has unexpected size %u", path, static_cast<unsigned>(size));
    file.close();
    return info;
  }
  const int n = file.read(gScratch, size);
  file.close();
  if (n != static_cast<int>(size)) {
    LOG_ERR(TAG, "Short read of %s", path);
    return info;
  }
  const size_t payload =
      v1 ? PAYLOAD_BYTES_V1
         : (legacy ? PAYLOAD_BYTES_V6 : (v7 ? PAYLOAD_BYTES_V7 : (v8 ? PAYLOAD_BYTES_V8 : PAYLOAD_BYTES)));
  const uint16_t version = progress_record::readU16(gScratch + 4);
  const bool versionOk = v1       ? version == VERSION_V1
                         : legacy ? (version >= 2 && version <= 6)
                         : v7     ? version == 7
                         : v8     ? version == 8
                                  : version == DogStore::VERSION;
  if (progress_record::readU32(gScratch) != DogStore::MAGIC || !versionOk ||
      progress_record::readU16(gScratch + 6) != payload) {
    LOG_ERR(TAG, "%s has an unknown header", path);
    return info;
  }
  if (progress_record::readU32(gScratch + payload + 4) != progress_record::crc32(gScratch, payload + 4)) {
    LOG_ERR(TAG, "%s failed its CRC; using the other slot", path);
    return info;
  }
  info.valid = true;
  info.seq = progress_record::readU32(gScratch + payload);
  if (out) {
    *out = dog::DogState{};
    memcpy(out, gScratch + HEADER_BYTES, payload - HEADER_BYTES);
    if (version < 9) {
      // The old ledger kept only each book's furthest page, so a jump ahead
      // locked out the pages in between. Start the new ledger empty: every page
      // can pay once more, which also frees any book that got locked.
      memset(out->legacyProgress, 0, sizeof(out->legacyProgress));
      out->legacyProgressCount = 0;
      out->legacyProgressNext = 0;
    }
    if (version < 5) {
      // Before version 5 these bytes were padding: never trust them.
      out->hedgehogDue = 0;
      out->stageReached = 0;
    }
    if (version < 6 && out->hasDog) {
      // Keep the stage the pet had under the old growth thresholds (200 / 1000
      // pages) so a later puppy stage does not shrink a grown pet.
      out->stageReached = out->totalPages >= 1000 ? 2 : (out->totalPages >= 200 ? 1 : 0);
    }
    uint32_t oldPerPoint = version < 7 ? legacySecondsPerPoint(version) : out->secondsPerPoint;
    if (oldPerPoint == 0 || oldPerPoint > dog::kSecondsPerDay) oldPerPoint = dog::kSecondsPerPoint;  // damaged
    if (oldPerPoint != dog::kSecondsPerPoint) {
      // Same points, new decay rate (an older save or a retuned build).
      out->hungerSeconds = out->hungerSeconds / oldPerPoint * dog::kSecondsPerPoint;
      out->happinessSeconds = out->happinessSeconds / oldPerPoint * dog::kSecondsPerPoint;
      LOG_INF(TAG, "Rescaled %s from %u to %u seconds per point", path, static_cast<unsigned>(oldPerPoint),
              static_cast<unsigned>(dog::kSecondsPerPoint));
    }
    out->secondsPerPoint = dog::kSecondsPerPoint;
    if (v1) {
      // No achievement fields yet: the well-fed week starts counting now.
      out->wellFedSince = out->hungerSeconds > 0 ? out->lastTickTime : 0;
      if (out->sitter) out->sitterStart = out->lastTickTime;
    }
  }
  return info;
}

void terminate(dog::CustomPet& c) {
  c.id[sizeof(c.id) - 1] = '\0';
  c.species[sizeof(c.species) - 1] = '\0';
  c.young[sizeof(c.young) - 1] = '\0';
  c.name[sizeof(c.name) - 1] = '\0';
}

// One custom pet's details beside its memorial, matched by kind and end time.
struct CustomMemorial {
  uint32_t endTime;
  uint8_t kind;
  uint8_t reserved[3];
  dog::CustomPet pet;
};
static_assert(sizeof(CustomMemorial) == 8 + sizeof(dog::CustomPet), "CustomMemorial is persisted as raw bytes");

bool validItem(const dog::Item item) { return item == dog::Item::None || dog::isRealItem(item); }

// Raw bytes came off a removable card: reject values the engine cannot handle.
void sanitize(dog::DogState& s) {
  if (static_cast<uint8_t>(s.breed) >= dog::kBreedCount) s.breed = dog::Breed::Husky;
  terminate(s.custom);
  if (s.breed == dog::Breed::Custom && !s.custom.id[0]) s.breed = dog::Breed::Husky;
  s.nameIndex = static_cast<uint8_t>(s.nameIndex % dog::kNameTableCount);
  if (s.hungerSeconds > dog::kStatMaxSeconds) s.hungerSeconds = dog::kStatMaxSeconds;
  if (s.happinessSeconds > dog::kStatMaxSeconds) s.happinessSeconds = dog::kStatMaxSeconds;
  if (s.biscuits > dog::kWalletCap) s.biscuits = dog::kWalletCap;
  for (uint8_t i = 0; i < dog::kSlotCount; ++i) {
    if (!validItem(s.equipped[i]) ||
        (dog::isRealItem(s.equipped[i]) && static_cast<uint8_t>(dog::slotOf(s.equipped[i])) != i)) {
      s.equipped[i] = dog::Item::None;
    }
  }
  for (dog::Item& item : s.backpack) {
    if (!validItem(item)) item = dog::Item::None;
  }
  if (!validItem(s.pendingItem)) s.pendingItem = dog::Item::None;
  if (s.ledgerCount > dog::kLedgerBooks) s.ledgerCount = dog::kLedgerBooks;
  if (s.ledgerNext >= dog::kLedgerBooks) s.ledgerNext = 0;
  for (dog::BookLedger& book : s.ledger) {
    for (dog::PageRange& r : book.read) {
      if (r.end <= r.start) r = dog::PageRange{};  // damaged: forget it (the pages may pay again)
    }
  }
  if (s.paidCount > dog::kPaidBooksCap) s.paidCount = dog::kPaidBooksCap;
  if (s.paidNext >= dog::kPaidBooksCap) s.paidNext = 0;
  s.earned &= dog::kAllAchievements;
  s.everEarned = (s.everEarned | s.earned) & dog::kAllAchievements;
  s.unseen &= s.earned;
  s.hedgehogDue = s.hedgehogDue ? 1 : 0;
  if (s.stageReached > 2 || !s.hasDog) s.stageReached = s.hasDog ? 2 : 0;
}

const char* memorialPath(const dog::MemorialKind kind) {
  return kind == dog::MemorialKind::Retired ? DogStore::RETIRED_PATH : DogStore::CEMETERY_PATH;
}

}  // namespace

DogStore& DogStore::instance() {
  static DogStore store;
  return store;
}

bool DogStore::load() {
  // Find the newest valid slot first, then read only that one straight into
  // state_: no second copy of the state (about 1.9 KB) in RAM.
  const SlotInfo p = readSlot(STATE_PATH, nullptr);
  const SlotInfo b = readSlot(STATE_BACKUP_PATH, nullptr);
  dirty_ = false;
  state_ = dog::DogState{};
  if (!p.valid && !b.valid) return false;
  const bool useBackup = b.valid && (!p.valid || progress_record::seqNewer(b.seq, p.seq));
  const char* path = useBackup ? STATE_BACKUP_PATH : STATE_PATH;
  if (!readSlot(path, &state_).valid) {
    // Changed between the two reads (should never happen): start fresh rather than half-load.
    LOG_ERR(TAG, "%s could not be read again", path);
    state_ = dog::DogState{};
    return false;
  }
  sanitize(state_);
  LOG_INF(TAG, "Loaded dog state from %s", path);
  return true;
}

bool DogStore::saveIfDirty() { return dirty_ ? save() : true; }

bool DogStore::save() {
  if (!Storage.ensureDirectoryExists("/.crosspoint")) {
    LOG_ERR(TAG, "Could not create /.crosspoint");
    return false;
  }
  const SlotInfo p = readSlot(STATE_PATH, nullptr);
  const SlotInfo b = readSlot(STATE_BACKUP_PATH, nullptr);
  uint32_t seq = 1;
  if (p.valid || b.valid) {
    const uint32_t latest = (p.valid && (!b.valid || progress_record::seqNewer(p.seq, b.seq))) ? p.seq : b.seq;
    seq = latest + 1;
  }
  // Overwrite the slot that is not the newest valid one.
  const bool primaryIsNewest = p.valid && (!b.valid || progress_record::seqNewer(p.seq, b.seq));
  const char* target = primaryIsNewest ? STATE_BACKUP_PATH : STATE_PATH;

  progress_record::writeU32(gScratch, MAGIC);
  progress_record::writeU16(gScratch + 4, VERSION);
  progress_record::writeU16(gScratch + 6, static_cast<uint16_t>(PAYLOAD_BYTES));
  state_.secondsPerPoint = dog::kSecondsPerPoint;
  memcpy(gScratch + HEADER_BYTES, &state_, sizeof(dog::DogState));
  progress_record::writeU32(gScratch + PAYLOAD_BYTES, seq);
  progress_record::writeU32(gScratch + PAYLOAD_BYTES + 4, progress_record::crc32(gScratch, PAYLOAD_BYTES + 4));
  if (!writeFileInPlace(TAG, target, gScratch, FILE_BYTES)) {
    LOG_ERR(TAG, "Dog state save failed");
    return false;
  }
  dirty_ = false;
  return true;
}

bool DogStore::appendMemorial(const dog::MemorialRecord& record) {
  if (!Storage.ensureDirectoryExists("/.crosspoint")) {
    LOG_ERR(TAG, "Could not create /.crosspoint");
    return false;
  }
  const char* path = memorialPath(record.kind);
  HalFile file = Storage.open(path, O_RDWR | O_CREAT);
  if (!file) {
    LOG_ERR(TAG, "Could not open %s", path);
    return false;
  }
  // Drop a torn trailing record so records stay aligned.
  const size_t aligned = file.fileSize() - file.fileSize() % sizeof(dog::MemorialRecord);
  if (!file.seekSet(aligned)) {
    LOG_ERR(TAG, "Could not seek %s", path);
    file.close();
    return false;
  }
  const size_t written = file.write(reinterpret_cast<const uint8_t*>(&record), sizeof(record));
  file.flush();
  const bool synced = file.sync();
  const bool closed = file.close();
  if (written != sizeof(record) || !synced || !closed) {
    LOG_ERR(TAG, "Could not append to %s", path);
    return false;
  }
  if (record.breed == dog::Breed::Custom) appendCustomMemorial(record);
  return true;
}

void DogStore::appendCustomMemorial(const dog::MemorialRecord& record) {
  CustomMemorial entry{};
  entry.endTime = record.endTime;
  entry.kind = static_cast<uint8_t>(record.kind);
  entry.pet = state_.custom;  // the engine keeps it until the next adoption
  HalFile file = Storage.open(CUSTOM_MEMORIALS_PATH, O_RDWR | O_CREAT);
  if (!file) {
    LOG_ERR(TAG, "Could not open %s", CUSTOM_MEMORIALS_PATH);
    return;
  }
  const size_t aligned = file.fileSize() - file.fileSize() % sizeof(CustomMemorial);
  const bool ok = file.seekSet(aligned) &&
                  file.write(reinterpret_cast<const uint8_t*>(&entry), sizeof(entry)) == sizeof(entry);
  file.flush();
  file.sync();
  file.close();
  if (!ok) LOG_ERR(TAG, "Could not append to %s", CUSTOM_MEMORIALS_PATH);
}

bool DogStore::readCustomMemorial(const dog::MemorialRecord& record, dog::CustomPet& out) const {
  out = dog::CustomPet{};
  if (record.breed != dog::Breed::Custom || !Storage.exists(CUSTOM_MEMORIALS_PATH)) return false;
  HalFile file;
  if (!Storage.openFileForRead(TAG, CUSTOM_MEMORIALS_PATH, file)) return false;
  const size_t count = file.fileSize() / sizeof(CustomMemorial);
  CustomMemorial entry{};
  bool found = false;
  // Newest first: a match is almost always near the end.
  for (size_t i = count; i-- > 0 && !found;) {
    if (!file.seekSet(i * sizeof(CustomMemorial)) ||
        file.read(&entry, sizeof(entry)) != static_cast<int>(sizeof(entry))) {
      LOG_ERR(TAG, "Could not read %s", CUSTOM_MEMORIALS_PATH);
      break;
    }
    found = entry.endTime == record.endTime && entry.kind == static_cast<uint8_t>(record.kind);
  }
  file.close();
  if (!found) return false;
  out = entry.pet;
  terminate(out);
  return true;
}

uint16_t DogStore::memorialCount(const dog::MemorialKind kind) const {
  const char* path = memorialPath(kind);
  if (!Storage.exists(path)) return 0;
  HalFile file;
  if (!Storage.openFileForRead(TAG, path, file)) return 0;
  const size_t count = file.fileSize() / sizeof(dog::MemorialRecord);
  file.close();
  return static_cast<uint16_t>(count > 0xFFFF ? 0xFFFF : count);
}

bool DogStore::readMemorial(const dog::MemorialKind kind, const uint16_t index, dog::MemorialRecord& out) const {
  const uint16_t count = memorialCount(kind);
  if (index >= count) return false;
  const char* path = memorialPath(kind);
  HalFile file;
  if (!Storage.openFileForRead(TAG, path, file)) return false;
  const size_t offset = static_cast<size_t>(count - 1 - index) * sizeof(dog::MemorialRecord);
  const bool ok = file.seekSet(offset) &&
                  file.read(&out, sizeof(dog::MemorialRecord)) == static_cast<int>(sizeof(dog::MemorialRecord));
  file.close();
  if (!ok) {
    LOG_ERR(TAG, "Could not read memorial %u from %s", index, path);
    return false;
  }
  if (static_cast<uint8_t>(out.breed) >= dog::kBreedCount) out.breed = dog::Breed::Husky;
  out.nameIndex = static_cast<uint8_t>(out.nameIndex % dog::kNameTableCount);
  if (static_cast<uint8_t>(out.finalStage) > static_cast<uint8_t>(dog::Stage::Senior))
    out.finalStage = dog::Stage::Puppy;
  if (!dog::isRealItem(out.favoriteItem)) out.favoriteItem = dog::Item::None;
  out.kind = kind;
  return true;
}

void DogStore::resetForTest() {
  state_ = dog::DogState{};
  dirty_ = false;
}
