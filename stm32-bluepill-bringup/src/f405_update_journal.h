#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "f405_update_image.h"

namespace f405_update {

static constexpr uint32_t kJournalAddress = 0x08010000u;
static constexpr size_t kJournalSize = 0x10000u;
static constexpr size_t kRecordSize = 36;
static constexpr size_t kJournalSlots = kJournalSize / kRecordSize;
static constexpr uint32_t kJournalMagic = 0x314A3446u;
static constexpr uint32_t kJournalCommit = 0x4D4F434Au;

enum class JournalPhase : uint32_t { Active = 1, Installing = 2, Recovery = 3 };
enum class JournalResult { Ok, Io, Corrupt, Full };

struct JournalEntry {
  JournalPhase phase;
  ImageHeader image;
};

struct JournalScan {
  bool has_entry;
  JournalEntry latest;
  size_t next_slot;
};

inline void writeLe32(uint8_t* dest, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) dest[i] = static_cast<uint8_t>(value >> (8 * i));
}

inline bool headerFieldsValid(const ImageHeader& header) {
  return header.version == kHeaderVersion && header.target == kTargetF405 &&
         header.link_address == kAppAddress && header.image_size >= 8 &&
         header.image_size <= kAppCapacity;
}

inline void encodeJournalEntry(const JournalEntry& entry, uint8_t* record) {
  writeLe32(record, kJournalMagic);
  writeLe32(record + 4, static_cast<uint32_t>(entry.phase));
  writeLe32(record + 8, entry.image.version);
  writeLe32(record + 12, entry.image.target);
  writeLe32(record + 16, entry.image.link_address);
  writeLe32(record + 20, entry.image.image_size);
  writeLe32(record + 24, entry.image.image_crc32);
  writeLe32(record + 28, uart4_update::crc32(record, 28));
  writeLe32(record + 32, kJournalCommit);
}

inline bool decodeJournalEntry(const uint8_t* record, JournalEntry& entry) {
  if (readLe32(record) != kJournalMagic || readLe32(record + 32) != kJournalCommit ||
      readLe32(record + 28) != uart4_update::crc32(record, 28)) return false;
  const uint32_t phase = readLe32(record + 4);
  if (phase != static_cast<uint32_t>(JournalPhase::Active) &&
      phase != static_cast<uint32_t>(JournalPhase::Installing) &&
      phase != static_cast<uint32_t>(JournalPhase::Recovery)) return false;
  const ImageHeader header = {
      readLe32(record + 8), readLe32(record + 12), readLe32(record + 16),
      readLe32(record + 20), readLe32(record + 24)};
  if (!headerFieldsValid(header)) return false;
  entry = {static_cast<JournalPhase>(phase), header};
  return true;
}

// Backend supplies bool read(address, buffer, length) and
// bool programWord(address, value); the commit word is programmed last.
template <typename Backend>
JournalResult scanJournal(Backend& backend, JournalScan& result) {
  JournalScan scan = {};
  uint8_t record[kRecordSize];
  for (size_t slot = 0; slot < kJournalSlots; ++slot) {
    if (!backend.read(kJournalAddress + slot * kRecordSize, record, sizeof(record))) {
      return JournalResult::Io;
    }
    bool erased = true;
    for (size_t i = 0; i < sizeof(record); ++i) erased &= record[i] == 0xFF;
    if (erased) continue;
    scan.next_slot = slot + 1;
    if (readLe32(record + 32) != kJournalCommit) continue;
    JournalEntry entry = {};
    if (!decodeJournalEntry(record, entry)) return JournalResult::Corrupt;
    scan.latest = entry;
    scan.has_entry = true;
  }
  result = scan;
  return JournalResult::Ok;
}

template <typename Backend>
JournalResult appendJournal(Backend& backend, const JournalEntry& entry) {
  if (!headerFieldsValid(entry.image) ||
      (entry.phase != JournalPhase::Active && entry.phase != JournalPhase::Installing &&
       entry.phase != JournalPhase::Recovery)) {
    return JournalResult::Corrupt;
  }
  JournalScan scan = {};
  const JournalResult status = scanJournal(backend, scan);
  if (status != JournalResult::Ok) return status;
  if (scan.next_slot >= kJournalSlots) return JournalResult::Full;

  uint8_t encoded[kRecordSize];
  uint8_t readback[kRecordSize];
  encodeJournalEntry(entry, encoded);
  const uint32_t address = kJournalAddress + scan.next_slot * kRecordSize;
  for (size_t offset = 0; offset < kRecordSize - 4; offset += 4) {
    if (!backend.programWord(address + offset, readLe32(encoded + offset))) {
      return JournalResult::Io;
    }
  }
  if (!backend.read(address, readback, kRecordSize - 4) ||
      memcmp(encoded, readback, kRecordSize - 4) != 0 ||
      !backend.programWord(address + kRecordSize - 4, kJournalCommit) ||
      !backend.read(address, readback, kRecordSize) ||
      memcmp(encoded, readback, kRecordSize) != 0) {
    return JournalResult::Io;
  }
  return JournalResult::Ok;
}

}  // namespace f405_update
