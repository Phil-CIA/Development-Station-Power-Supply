#include <string.h>
#include <unity.h>

#include "f405_update_image.h"

using f405_update::ImageHeader;
using f405_update::ImageResult;

void setUp() {}
void tearDown() {}

static void putLe32(uint8_t* dest, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) dest[i] = static_cast<uint8_t>(value >> (8 * i));
}

static ImageHeader makeImage(uint8_t* image, size_t size) {
  memset(image, 0xA5, size);
  putLe32(image, f405_update::kRamEnd);
  putLe32(image + 4, f405_update::kAppAddress + 9);
  return {f405_update::kHeaderVersion, f405_update::kTargetF405,
          f405_update::kAppAddress, static_cast<uint32_t>(size),
          uart4_update::crc32(image, size)};
}

void test_valid_image_and_corruption() {
  uint8_t image[32];
  const ImageHeader header = makeImage(image, sizeof(image));
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Ok);
  image[12] ^= 1;
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Checksum);
}

void test_rejects_wrong_target_link_and_version() {
  uint8_t image[32];
  ImageHeader header = makeImage(image, sizeof(image));
  header.version++;
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Header);
  header = makeImage(image, sizeof(image));
  header.target++;
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Header);
  header = makeImage(image, sizeof(image));
  header.link_address += 0x20000;
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Header);
}

void test_rejects_invalid_lengths_before_read() {
  uint8_t image[32];
  ImageHeader header = makeImage(image, sizeof(image));
  TEST_ASSERT_TRUE(f405_update::validateImage(header, nullptr, sizeof(image)) == ImageResult::Length);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image) - 1) == ImageResult::Length);
  header.image_size = 7;
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Length);
  header.image_size = f405_update::kAppCapacity + 1;
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, header.image_size) == ImageResult::Length);
}

void test_rejects_invalid_stack_and_reset_vectors() {
  uint8_t image[32];
  const ImageHeader header = makeImage(image, sizeof(image));
  putLe32(image, f405_update::kRamStart);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
  putLe32(image, f405_update::kRamEnd + 8);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
  putLe32(image, f405_update::kRamEnd - 4);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
  putLe32(image, f405_update::kRamEnd);
  putLe32(image + 4, f405_update::kAppAddress + 8);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
  putLe32(image + 4, f405_update::kAppAddress - 1);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
  putLe32(image + 4, f405_update::kAppAddress + 1);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
  putLe32(image + 4, f405_update::kAppAddress + sizeof(image) + 1);
  TEST_ASSERT_TRUE(f405_update::validateImage(header, image, sizeof(image)) == ImageResult::Vector);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_valid_image_and_corruption);
  RUN_TEST(test_rejects_wrong_target_link_and_version);
  RUN_TEST(test_rejects_invalid_lengths_before_read);
  RUN_TEST(test_rejects_invalid_stack_and_reset_vectors);
  return UNITY_END();
}
