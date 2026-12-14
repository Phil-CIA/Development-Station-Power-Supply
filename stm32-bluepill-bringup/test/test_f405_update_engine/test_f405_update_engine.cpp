#include <string.h>
#include <unity.h>

#include "f405_update_engine.h"
#include "f405_update_protocol.h"

using namespace f405_update;

struct FakeFlash {
  static constexpr uint32_t base = 0x08000000;
  uint8_t bytes[0x100000];
  int fail_program;
  int fail_erase;
  int programs;
  int erases;

  void reset() {
    memset(bytes, 0xFF, sizeof(bytes));
    fail_program = fail_erase = -1;
    programs = erases = 0;
  }
  const uint8_t* map(uint32_t address, size_t count) {
    if (address < base || count > sizeof(bytes) || address - base > sizeof(bytes) - count) {
      return nullptr;
    }
    return bytes + address - base;
  }
  bool read(uint32_t address, uint8_t* out, size_t count) {
    const uint8_t* p = map(address, count);
    if (!p) return false;
    memcpy(out, p, count);
    return true;
  }
  bool programWord(uint32_t address, uint32_t word) {
    if (fail_program >= 0 && programs++ >= fail_program) return false;
    if ((address & 3u) || !map(address, 4)) return false;
    uint8_t input[4];
    writeLe32(input, word);
    uint8_t* out = bytes + address - base;
    for (size_t i = 0; i < 4; ++i) {
      if ((out[i] & input[i]) != input[i]) return false;
    }
    for (size_t i = 0; i < 4; ++i) out[i] &= input[i];
    return true;
  }
  bool eraseSector(uint8_t sector) {
    if (fail_erase >= 0 && erases++ >= fail_erase) return false;
    if (sector < 5 || sector > 10) return false;
    memset(bytes + 0x20000 + (sector - 5) * 0x20000, 0xFF, 0x20000);
    return true;
  }
};

static FakeFlash flash;
static uint8_t old_image[128];
static uint8_t new_image[131];
static ImageHeader old_header;
static ImageHeader new_header;

static ImageHeader makeImage(uint8_t* image, size_t size, uint8_t fill) {
  memset(image, fill, size);
  writeLe32(image, kRamEnd);
  writeLe32(image + 4, kAppAddress + 9);
  return {kHeaderVersion, kTargetF405, kAppAddress, static_cast<uint32_t>(size),
          uart4_update::crc32(image, size)};
}

void setUp() {
  flash.reset();
  old_header = makeImage(old_image, sizeof(old_image), 0xA5);
  new_header = makeImage(new_image, sizeof(new_image), 0x69);
  memcpy(flash.bytes + kAppAddress - FakeFlash::base, old_image, sizeof(old_image));
  TEST_ASSERT_TRUE(appendJournal(flash, {JournalPhase::Active, old_header}) == JournalResult::Ok);
}
void tearDown() {}

static void stage(UpdateEngine<FakeFlash>& engine) {
  TEST_ASSERT_TRUE(engine.begin(new_header) == UpdateResult::Ok);
  for (size_t offset = 0; offset < sizeof(new_image); offset += 32) {
    const size_t count = sizeof(new_image) - offset < 32 ? sizeof(new_image) - offset : 32;
    TEST_ASSERT_TRUE(engine.write(offset, new_image + offset, count) == UpdateResult::Ok);
  }
}

void test_transfer_commit_and_retries() {
  UpdateEngine<FakeFlash> engine(flash);
  TEST_ASSERT_TRUE(engine.activeValid());
  stage(engine);
  TEST_ASSERT_TRUE(engine.write(0, new_image, 32) == UpdateResult::Ok);
  uint8_t bad[32] = {};
  TEST_ASSERT_TRUE(engine.write(0, bad, sizeof(bad)) == UpdateResult::Order);
  TEST_ASSERT_TRUE(engine.activeValid());
  TEST_ASSERT_TRUE(engine.commit() == UpdateResult::Ok);
  TEST_ASSERT_TRUE(engine.activeValid());
  TEST_ASSERT_EQUAL_UINT8_ARRAY(new_image, flash.map(kAppAddress, sizeof(new_image)),
                                sizeof(new_image));
}

void test_bad_or_interrupted_staging_preserves_active() {
  UpdateEngine<FakeFlash> engine(flash);
  TEST_ASSERT_TRUE(engine.begin(new_header) == UpdateResult::Ok);
  TEST_ASSERT_TRUE(engine.write(32, new_image, 32) == UpdateResult::Order);
  TEST_ASSERT_TRUE(engine.write(0, new_image, 32) == UpdateResult::Ok);
  UpdateEngine<FakeFlash> rebooted(flash);
  TEST_ASSERT_TRUE(rebooted.activeValid());
  TEST_ASSERT_TRUE(rebooted.resume() == UpdateResult::NotInstalling);
  stage(rebooted);
  flash.bytes[kStageAddress - FakeFlash::base + 40] ^= 1;
  TEST_ASSERT_TRUE(rebooted.commit() == UpdateResult::BadImage);
  TEST_ASSERT_TRUE(rebooted.activeValid());
}

void test_interrupted_install_resumes_from_staging() {
  UpdateEngine<FakeFlash> engine(flash);
  stage(engine);
  flash.programs = 0;
  flash.fail_program = 12;  // After journal commit, during active copy.
  TEST_ASSERT_TRUE(engine.commit() == UpdateResult::Io);
  flash.fail_program = -1;
  UpdateEngine<FakeFlash> rebooted(flash);
  TEST_ASSERT_FALSE(rebooted.activeValid());
  TEST_ASSERT_TRUE(rebooted.begin(new_header) == UpdateResult::Busy);
  TEST_ASSERT_TRUE(rebooted.resume() == UpdateResult::Ok);
  TEST_ASSERT_TRUE(rebooted.activeValid());
  TEST_ASSERT_EQUAL_UINT8_ARRAY(new_image, flash.map(kAppAddress, sizeof(new_image)),
                                sizeof(new_image));
}

void test_corrupt_staging_blocks_interrupted_recovery() {
  UpdateEngine<FakeFlash> engine(flash);
  stage(engine);
  flash.erases = 0;
  flash.fail_erase = 0;
  TEST_ASSERT_TRUE(engine.commit() == UpdateResult::Io);
  flash.fail_erase = -1;
  flash.bytes[kStageAddress - FakeFlash::base + 40] ^= 1;
  UpdateEngine<FakeFlash> rebooted(flash);
  TEST_ASSERT_TRUE(rebooted.resume() == UpdateResult::BadImage);
  TEST_ASSERT_FALSE(rebooted.activeValid());
  TEST_ASSERT_EQUAL_UINT8_ARRAY(old_image, flash.map(kAppAddress, sizeof(old_image)),
                                sizeof(old_image));
  stage(rebooted);
  TEST_ASSERT_FALSE(rebooted.activeValid());
  TEST_ASSERT_TRUE(rebooted.commit() == UpdateResult::Ok);
  TEST_ASSERT_TRUE(rebooted.activeValid());
}

void test_recovery_after_each_active_erase_interruption() {
  for (int failure = 0; failure < 3; ++failure) {
    setUp();
    UpdateEngine<FakeFlash> engine(flash);
    stage(engine);
    flash.erases = 0;
    flash.fail_erase = failure;
    TEST_ASSERT_TRUE(engine.commit() == UpdateResult::Io);
    flash.fail_erase = -1;
    UpdateEngine<FakeFlash> rebooted(flash);
    TEST_ASSERT_FALSE(rebooted.activeValid());
    TEST_ASSERT_TRUE(rebooted.resume() == UpdateResult::Ok);
    TEST_ASSERT_TRUE(rebooted.activeValid());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(new_image, flash.map(kAppAddress, sizeof(new_image)),
                                  sizeof(new_image));
  }
}

void test_recovery_after_program_failures() {
  for (int failure = 0; failure < 52; ++failure) {
    setUp();
    UpdateEngine<FakeFlash> engine(flash);
    stage(engine);
    flash.programs = 0;
    flash.fail_program = failure;
    const UpdateResult result = engine.commit();
    flash.fail_program = -1;
    UpdateEngine<FakeFlash> rebooted(flash);
    if (result != UpdateResult::Ok) {
      JournalScan scan = {};
      TEST_ASSERT_TRUE(scanJournal(flash, scan) == JournalResult::Ok);
      if (scan.latest.phase == JournalPhase::Installing) {
        TEST_ASSERT_TRUE(rebooted.resume() == UpdateResult::Ok);
      }
    }
    TEST_ASSERT_TRUE(rebooted.activeValid());
  }
}

void test_protocol_enforces_safety_and_duplicate_requests() {
  UpdateEngine<FakeFlash> engine(flash);
  UpdateProtocol<FakeFlash> protocol(flash, engine);
  uart4_update::Frame request = {};
  request.sequence = 1;
  request.opcode = static_cast<uint8_t>(Opcode::Begin);
  request.payload_size = 20;
  writeLe32(request.payload, new_header.version);
  writeLe32(request.payload + 4, new_header.target);
  writeLe32(request.payload + 8, new_header.link_address);
  writeLe32(request.payload + 12, new_header.image_size);
  writeLe32(request.payload + 16, new_header.image_crc32);
  bool boot = false;
  auto reply = protocol.handle(request, false, boot);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ProtocolStatus::Unsafe), reply.payload[0]);
  TEST_ASSERT_TRUE(engine.activeValid());
  request.sequence++;
  flash.fail_erase = 100;
  reply = protocol.handle(request, true, boot);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ProtocolStatus::Ok), reply.payload[0]);
  TEST_ASSERT_EQUAL_INT(3, flash.erases);
  reply = protocol.handle(request, true, boot);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ProtocolStatus::Ok), reply.payload[0]);
  TEST_ASSERT_EQUAL_INT(3, flash.erases);
  request.payload[0] ^= 1;
  reply = protocol.handle(request, true, boot);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ProtocolStatus::Sequence), reply.payload[0]);
}

void test_protocol_full_transfer_through_encoded_frames() {
  UpdateEngine<FakeFlash> engine(flash);
  UpdateProtocol<FakeFlash> protocol(flash, engine);
  uart4_update::Frame request = {};
  bool boot = false;
  auto exchange = [&](Opcode opcode, const uint8_t* payload, size_t size) {
    request.sequence++;
    request.opcode = static_cast<uint8_t>(opcode);
    request.payload_size = size;
    if (size) memcpy(request.payload, payload, size);
    char line[uart4_update::kMaxLine + 1];
    TEST_ASSERT_TRUE(uart4_update::encode(request, line, sizeof(line)));
    uart4_update::Frame parsed = {};
    TEST_ASSERT_TRUE(uart4_update::parse(line, strlen(line), parsed) == uart4_update::ParseResult::Ok);
    const auto reply = protocol.handle(parsed, true, boot);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ProtocolStatus::Ok), reply.payload[0]);
    TEST_ASSERT_TRUE(uart4_update::encode(reply, line, sizeof(line)));
    TEST_ASSERT_TRUE(uart4_update::parse(line, strlen(line), parsed) == uart4_update::ParseResult::Ok);
    TEST_ASSERT_EQUAL_UINT32(request.sequence, parsed.sequence);
  };
  uint8_t header_bytes[20];
  writeLe32(header_bytes, new_header.version);
  writeLe32(header_bytes + 4, new_header.target);
  writeLe32(header_bytes + 8, new_header.link_address);
  writeLe32(header_bytes + 12, new_header.image_size);
  writeLe32(header_bytes + 16, new_header.image_crc32);
  exchange(Opcode::Status, nullptr, 0);
  exchange(Opcode::Begin, header_bytes, sizeof(header_bytes));
  for (size_t offset = 0; offset < sizeof(new_image); offset += 28) {
    uint8_t data[32];
    writeLe32(data, offset);
    const size_t count = sizeof(new_image) - offset < 28 ? sizeof(new_image) - offset : 28;
    memcpy(data + 4, new_image + offset, count);
    exchange(Opcode::Data, data, count + 4);
  }
  exchange(Opcode::Commit, nullptr, 0);
  exchange(Opcode::Boot, nullptr, 0);
  TEST_ASSERT_TRUE(boot);
  TEST_ASSERT_TRUE(engine.activeValid());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_transfer_commit_and_retries);
  RUN_TEST(test_bad_or_interrupted_staging_preserves_active);
  RUN_TEST(test_interrupted_install_resumes_from_staging);
  RUN_TEST(test_corrupt_staging_blocks_interrupted_recovery);
  RUN_TEST(test_recovery_after_each_active_erase_interruption);
  RUN_TEST(test_recovery_after_program_failures);
  RUN_TEST(test_protocol_enforces_safety_and_duplicate_requests);
  RUN_TEST(test_protocol_full_transfer_through_encoded_frames);
  return UNITY_END();
}
