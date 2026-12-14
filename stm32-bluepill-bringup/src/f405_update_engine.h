#pragma once

#include "f405_update_journal.h"

namespace f405_update {

static constexpr uint32_t kStageAddress = 0x08080000u;
static constexpr uint8_t kActiveFirstSector = 5;
static constexpr uint8_t kStageFirstSector = 8;
static constexpr uint8_t kSlotSectorCount = 3;

enum class UpdateResult {
  Ok, Invalid, Busy, Order, Io, Journal, NoSpace, BadImage, NotInstalling
};

// Backend also supplies map(address, length) and eraseSector(sector).
// The caller must enforce output safety and transport authorization.
template <typename Backend>
class UpdateEngine {
 public:
  explicit UpdateEngine(Backend& backend) : backend_(backend) {}

  UpdateResult begin(const ImageHeader& header) {
    receiving_ = false;
    if (!headerFieldsValid(header)) return UpdateResult::Invalid;
    JournalScan scan = {};
    if (scanJournal(backend_, scan) != JournalResult::Ok) return UpdateResult::Journal;
    if (scan.has_entry && scan.latest.phase == JournalPhase::Installing) {
      if (validAt(kStageAddress, scan.latest.image)) return UpdateResult::Busy;
      if (scan.next_slot > kJournalSlots - 3) return UpdateResult::NoSpace;
      if (appendJournal(backend_, {JournalPhase::Recovery, scan.latest.image}) != JournalResult::Ok) {
        return UpdateResult::Journal;
      }
      ++scan.next_slot;
    }
    if (scan.next_slot > kJournalSlots - 2) return UpdateResult::NoSpace;
    for (uint8_t i = 0; i < kSlotSectorCount; ++i) {
      if (!backend_.eraseSector(kStageFirstSector + i)) return UpdateResult::Io;
    }
    header_ = header;
    next_ = 0;
    receiving_ = true;
    return UpdateResult::Ok;
  }

  UpdateResult write(uint32_t offset, const uint8_t* data, size_t size) {
    if (!receiving_ || !data || size == 0 || size > uart4_update::kMaxPayload ||
        offset > header_.image_size || size > header_.image_size - offset) {
      return UpdateResult::Invalid;
    }
    if (offset < next_) {
      if (size > next_ - offset) return UpdateResult::Order;
      const uint8_t* stored = backend_.map(kStageAddress + offset, size);
      return stored && memcmp(stored, data, size) == 0 ? UpdateResult::Ok : UpdateResult::Order;
    }
    if (offset != next_ || (offset & 3u) ||
        ((size & 3u) && size != header_.image_size - offset)) {
      return UpdateResult::Order;
    }
    for (size_t i = 0; i < size; i += 4) {
      uint8_t word[4] = {0xFF, 0xFF, 0xFF, 0xFF};
      const size_t count = size - i < 4 ? size - i : 4;
      memcpy(word, data + i, count);
      const uint32_t address = kStageAddress + offset + i;
      if (readLe32(word) != 0xFFFFFFFFu && !backend_.programWord(address, readLe32(word))) {
        receiving_ = false;
        return UpdateResult::Io;
      }
      const uint8_t* written = backend_.map(address, 4);
      if (!written || memcmp(written, word, 4) != 0) {
        receiving_ = false;
        return UpdateResult::Io;
      }
    }
    next_ += size;
    return UpdateResult::Ok;
  }

  UpdateResult commit() {
    if (!receiving_ || next_ != header_.image_size) return UpdateResult::Order;
    receiving_ = false;
    if (!validAt(kStageAddress, header_)) return UpdateResult::BadImage;
    if (appendJournal(backend_, {JournalPhase::Installing, header_}) != JournalResult::Ok) {
      return UpdateResult::Journal;
    }
    return install(header_);
  }

  UpdateResult resume() {
    JournalScan scan = {};
    if (scanJournal(backend_, scan) != JournalResult::Ok) return UpdateResult::Journal;
    if (!scan.has_entry || scan.latest.phase != JournalPhase::Installing) {
      return UpdateResult::NotInstalling;
    }
    if (!validAt(kStageAddress, scan.latest.image)) return UpdateResult::BadImage;
    return install(scan.latest.image);
  }

  bool activeValid() {
    JournalScan scan = {};
    return scanJournal(backend_, scan) == JournalResult::Ok && scan.has_entry &&
           scan.latest.phase == JournalPhase::Active &&
           validAt(kAppAddress, scan.latest.image);
  }

 private:
  bool validAt(uint32_t address, const ImageHeader& header) {
    const uint8_t* image = backend_.map(address, header.image_size);
    return image && validateImage(header, image, header.image_size) == ImageResult::Ok;
  }

  UpdateResult install(const ImageHeader& header) {
    // The committed Installing record and valid staging image precede erasure.
    for (uint8_t i = 0; i < kSlotSectorCount; ++i) {
      if (!backend_.eraseSector(kActiveFirstSector + i)) return UpdateResult::Io;
    }
    for (uint32_t offset = 0; offset < header.image_size; offset += 4) {
      const size_t count = header.image_size - offset < 4 ? header.image_size - offset : 4;
      const uint8_t* staged = backend_.map(kStageAddress + offset, count);
      if (!staged) return UpdateResult::Io;
      uint8_t word[4] = {0xFF, 0xFF, 0xFF, 0xFF};
      memcpy(word, staged, count);
      if (readLe32(word) != 0xFFFFFFFFu &&
          !backend_.programWord(kAppAddress + offset, readLe32(word))) return UpdateResult::Io;
    }
    if (!validAt(kAppAddress, header)) return UpdateResult::BadImage;
    if (appendJournal(backend_, {JournalPhase::Active, header}) != JournalResult::Ok) {
      return UpdateResult::Journal;
    }
    return UpdateResult::Ok;
  }

  Backend& backend_;
  ImageHeader header_ = {};
  uint32_t next_ = 0;
  bool receiving_ = false;
};

}  // namespace f405_update
