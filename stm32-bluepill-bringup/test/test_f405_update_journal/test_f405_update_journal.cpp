#include <string.h>
#include <unity.h>

#include "f405_update_journal.h"

using namespace f405_update;

struct FakeFlash {
  uint8_t data[kJournalSize];
  int fail_after;
  size_t tear_bytes;
  size_t writes;

  void reset() { memset(data, 0xFF, sizeof(data)); fail_after = -1; tear_bytes = 0; writes = 0; }
  bool read(uint32_t address, uint8_t* out, size_t count) {
    if (address < kJournalAddress || count > kJournalSize ||
        address - kJournalAddress > kJournalSize - count) return false;
    memcpy(out, data + address - kJournalAddress, count);
    return true;
  }
  bool programWord(uint32_t address, uint32_t value) {
    if (address < kJournalAddress || address - kJournalAddress > kJournalSize - 4) return false;
    uint8_t bytes[4];
    writeLe32(bytes, value);
    uint8_t* dest = data + address - kJournalAddress;
    if (fail_after >= 0 && writes++ >= static_cast<size_t>(fail_after)) {
      for (size_t i = 0; i < tear_bytes; ++i) dest[i] &= bytes[i];
      return false;
    }
    for (size_t i = 0; i < 4; ++i) {
      if ((dest[i] & bytes[i]) != bytes[i]) return false;
      dest[i] &= bytes[i];
    }
    return true;
  }
};

static FakeFlash flash;
static const ImageHeader header = {kHeaderVersion, kTargetF405, kAppAddress, 64, 0x12345678};

void setUp() { flash.reset(); }
void tearDown() {}

void test_append_scan_and_install_state() {
  JournalScan scan = {};
  TEST_ASSERT_TRUE(scanJournal(flash, scan) == JournalResult::Ok);
  TEST_ASSERT_FALSE(scan.has_entry);
  TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Active, header}) == JournalResult::Ok);
  TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Installing, header}) == JournalResult::Ok);
  TEST_ASSERT_TRUE(scanJournal(flash, scan) == JournalResult::Ok);
  TEST_ASSERT_TRUE(scan.has_entry);
  TEST_ASSERT_TRUE(scan.latest.phase == JournalPhase::Installing);
  TEST_ASSERT_EQUAL_UINT32(2, scan.next_slot);
  TEST_ASSERT_EQUAL_HEX32(header.image_crc32, scan.latest.image.image_crc32);
}

void test_interrupted_record_never_overrides_previous_commit() {
  TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Active, header}) == JournalResult::Ok);
  uint8_t original[kJournalSize];
  memcpy(original, flash.data, sizeof(original));
  for (int failure = 0; failure < 36; ++failure) {
    memcpy(flash.data, original, sizeof(original));
    flash.writes = 0;
    flash.fail_after = failure / 4;
    flash.tear_bytes = failure % 4;
    TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Installing, header}) == JournalResult::Io);
    JournalScan scan = {};
    TEST_ASSERT_TRUE(scanJournal(flash, scan) == JournalResult::Ok);
    TEST_ASSERT_TRUE(scan.latest.phase == JournalPhase::Active);
    flash.fail_after = -1;
    TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Installing, header}) == JournalResult::Ok);
    TEST_ASSERT_TRUE(scanJournal(flash, scan) == JournalResult::Ok);
    TEST_ASSERT_TRUE(scan.latest.phase == JournalPhase::Installing);
  }
}

void test_committed_corruption_and_full_journal_fail_closed() {
  TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Active, header}) == JournalResult::Ok);
  flash.data[20] ^= 1;
  JournalScan scan = {};
  TEST_ASSERT_TRUE(scanJournal(flash, scan) == JournalResult::Corrupt);
  flash.reset();
  memset(flash.data, 0, kJournalSlots * kRecordSize);
  TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Active, header}) == JournalResult::Full);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_append_scan_and_install_state);
  RUN_TEST(test_interrupted_record_never_overrides_previous_commit);
  RUN_TEST(test_committed_corruption_and_full_journal_fail_closed);
  return UNITY_END();
}
