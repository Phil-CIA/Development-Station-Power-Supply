#pragma once

#include <stddef.h>
#include <stdint.h>

#include "uart4_update_frame.h"

namespace f405_update {

static constexpr uint32_t kHeaderVersion = 1;
static constexpr uint32_t kTargetF405 = 0x00000405u;
static constexpr uint32_t kAppAddress = 0x08020000u;
static constexpr uint32_t kAppCapacity = 0x00060000u;
static constexpr uint32_t kRamStart = 0x20000000u;
static constexpr uint32_t kRamEnd = 0x20020000u;

// Logical fields; wire and journal encodings are explicitly little-endian.
struct ImageHeader {
  uint32_t version;
  uint32_t target;
  uint32_t link_address;
  uint32_t image_size;
  uint32_t image_crc32;
};

enum class ImageResult { Ok, Header, Length, Vector, Checksum };

inline uint32_t readLe32(const uint8_t* data) {
  return static_cast<uint32_t>(data[0]) |
         (static_cast<uint32_t>(data[1]) << 8) |
         (static_cast<uint32_t>(data[2]) << 16) |
         (static_cast<uint32_t>(data[3]) << 24);
}

// `image` points to at least `available` readable bytes, including vectors.
// The same linked image can be checked in RAM, the staging slot, or active
// flash; its reset vector always names its eventual active-slot address.
inline ImageResult validateImage(const ImageHeader& header,
                                 const uint8_t* image,
                                 size_t available) {
  if (header.version != kHeaderVersion || header.target != kTargetF405 ||
      header.link_address != kAppAddress) {
    return ImageResult::Header;
  }
  if (!image || header.image_size < 8 || header.image_size > kAppCapacity ||
      header.image_size > available) {
    return ImageResult::Length;
  }

  const uint32_t stack = readLe32(image);
  const uint32_t reset = readLe32(image + 4);
  const uint32_t reset_address = reset & ~1u;
  if (stack <= kRamStart || stack > kRamEnd || (stack & 7u) != 0 ||
      (reset & 1u) == 0 || reset_address < kAppAddress + 8 ||
      reset_address > kAppAddress + header.image_size - 2) {
    return ImageResult::Vector;
  }
  if (uart4_update::crc32(image, header.image_size) != header.image_crc32) {
    return ImageResult::Checksum;
  }
  return ImageResult::Ok;
}

}  // namespace f405_update
