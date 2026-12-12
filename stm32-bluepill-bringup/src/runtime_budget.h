#pragma once

#include <stddef.h>
#include <stdint.h>

namespace runtime_budget {

constexpr uint32_t kStackPaint = 0xA5A5A5A5u;

// Painted words run upward from `bottom` toward the stack top; `region_bytes`
// spans `bottom` to the stack top. Words below `skip_words` now belong to the
// heap, which may have grown into the paint since boot, so they are not read.
struct StackScan {
  size_t peak_bytes;       // Stack top down to the deepest changed word.
  size_t untouched_bytes;  // Painted, still-intact words above the heap.
  bool saturated;          // No intact paint remained to bound the peak.
};

inline StackScan scanStack(const volatile uint32_t* bottom, size_t painted_words, size_t skip_words,
                           size_t region_bytes) {
  size_t i = skip_words < painted_words ? skip_words : painted_words;
  const size_t first = i;
  while (i < painted_words && bottom[i] == kStackPaint) ++i;
  const size_t untouched = i - first;
  return {region_bytes - i * sizeof(uint32_t), untouched * sizeof(uint32_t), untouched == 0};
}

struct LoopTiming {
  uint64_t total_us = 0;
  uint64_t samples = 0;
  uint32_t max_us = 0;

  void record(uint32_t start_us, uint32_t end_us) {
    const uint32_t elapsed_us = end_us - start_us;
    total_us += elapsed_us;
    ++samples;
    if (elapsed_us > max_us) max_us = elapsed_us;
  }

  uint32_t averageUs() const {
    return samples == 0 ? 0 : static_cast<uint32_t>(total_us / samples);
  }
};

}  // namespace runtime_budget
