#pragma once

#include <stddef.h>
#include <stdint.h>

namespace runtime_budget {

constexpr uint32_t kStackPaint = 0xA5A5A5A5u;

inline size_t stackPeakBytes(const volatile uint32_t* bottom, size_t painted_words, size_t budget_bytes) {
  size_t untouched_words = 0;
  while (untouched_words < painted_words && bottom[untouched_words] == kStackPaint) {
    ++untouched_words;
  }
  return budget_bytes - untouched_words * sizeof(uint32_t);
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
