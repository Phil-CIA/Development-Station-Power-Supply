#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <string.h>
#include <Adafruit_AW9523.h>
#if defined(FIRMWARE_BOARD_F405RG)
#include <Adafruit_NeoPixel.h>
#endif

#include "aw_p10_heartbeat.h"
#include "control_policy.h"
#include "fault_diagnostic.h"
#include "led_policy.h"
#include "regulator_heartbeat.h"
#include "telemetry_encode.h"

#if defined(FIRMWARE_BOARD_F405RG)
#include "board_pins_f405rg.h"
#include "f405_clock.h"
#include "link_line.h"
#include "runtime_budget.h"
#else
#include "board_pins_f103c8.h"
#endif

#if defined(FIRMWARE_BOARD_F405RG)
static auto& SerialConsole = Serial;  // Native USB CDC.
#else
static auto& SerialConsole = Serial1;
#endif
#if defined(F405_UART4_LOADER_APP)
static_assert(VECT_TAB_OFFSET == 0x20000u, "Relocated application needs active-slot VTOR");
#endif
HardwareSerial SerialU3(PIN_UDI_RX, PIN_UDI_TX);
#if defined(FIRMWARE_BOARD_F405RG)
HardwareSerial SerialC3(PIN_C3_UART_RX, PIN_C3_UART_TX);
#endif

#ifndef STM32_ENABLE_BRINGUP_BENCH_COMMANDS
#define STM32_ENABLE_BRINGUP_BENCH_COMMANDS 0
#endif
// Rev-C netlist currently does not route FAULT_CRITICAL_SUM to an STM32 GPIO.
// Fault observation on Rev-C is handled through AW9523 input + INT signaling.
// U4 shift-register bits controlling 3.3V rail path (PMOS: 0=ON, 1=OFF)
static const uint8_t SR_BIT_3V3_HI = 3;
static const uint8_t SR_BIT_3V3_LO = 4;
static const uint8_t SR_BIT_ADJ_LO = 5;

static const uint8_t AHT20_ADDRESS = 0x38;
static const uint8_t INA3221_ADDR_5V = 0x40;
static const uint8_t INA3221_ADDR_3V3 = 0x41;
static const uint8_t AW95XX_ADDR_MIN = 0x58;
static const uint8_t AW95XX_ADDR_MAX = 0x5B;
static const uint8_t AW95XX_ADDR_ACTIVE = 0x58;
static const uint8_t AW95XX_REG_OUTPUT_P0 = 0x02;
static const uint8_t AW95XX_REG_OUTPUT_P1 = 0x03;
static const uint8_t AW95XX_REG_INPUT_P0 = 0x00;
static const uint8_t AW95XX_REG_INPUT_P1 = 0x01;
// Interrupt enable registers: 0 = enabled (AW9523B datasheet p. 18).
static const uint8_t AW95XX_REG_INT_EN_P0 = 0x06;
static const uint8_t AW95XX_REG_INT_EN_P1 = 0x07;
static const uint8_t AW95XX_INT_EN_P0_POLICY = 0x3F;  // Only P0.6/P0.7 fault inputs enabled.
static const uint8_t AW95XX_INT_EN_P1_POLICY = 0xFF;  // No P1 interrupts.
static const uint8_t AW95XX_REG_CONFIG_P0 = 0x04;
static const uint8_t AW95XX_REG_CONFIG_P1 = 0x05;
static const uint32_t FAULT_SAMPLE_REFRESH_MS = 1000;
static const uint8_t AW95XX_REG_GCR = 0x11;      // Global control register
static const uint8_t AW95XX_REG_LED_MODE_P0 = 0x12; // 1=GPIO, 0=LED current mode (per bit)
static const uint8_t AW95XX_REG_LED_MODE_P1 = 0x13; // 1=GPIO, 0=LED current mode (per bit)
static const uint8_t AW95XX_GCR_PORT_MODE_BIT = 0x10; // 1=push-pull, 0=open-drain
static const uint8_t AW95XX_CFG_P0_POLICY = 0xC0; // P0.0..P0.5 output, P0.6..P0.7 input
static const uint8_t AW95XX_P10_MASK = 0x01;
static const uint8_t AW95XX_P01_MASK = 0x02; // P0.1: ESP- GPIO 5V Hi (Q2/Q8 path)
static const uint8_t AW95XX_P02_MASK = 0x04; // P0.2: ESP- GPIO 5V Low (Q1/Q7 path)
static const uint8_t AW95XX_P03_MASK = 0x08; // P0.3: ESP- GPIO 3V3 High (Q5/Q11 path). Was
                                              // "Channel 3 Hi-Range" pre-Rev-B; Channel 3
                                              // is now the fixed 5V bootstrap supply, not
                                              // an adjustable output, but this AW9523 net
                                              // and its Q5/Q11 gate path are unchanged.
static const uint8_t AW95XX_P04_MASK = 0x10; // P0.4: ESP- GPIO 3V3 Low (Q4/Q10 path)
static const uint8_t AW95XX_P00_MASK = 0x01; // P0.0: ISET_MPU_5V -> Q3 gate path
static const uint8_t AW95XX_P05_MASK = 0x20; // P0.5: ISET_MPU_3V3 -> Q9 gate path
static const uint8_t AW95XX_P06_MASK = 0x40; // P0.6: input, FAULT_WARNING_SUM (schematic-confirmed)
static const uint8_t AW95XX_P07_MASK = 0x80; // P0.7: input, FAULT_CRITICAL_SUM (schematic-confirmed).
                                              // Same net also drives Q12's gate (via D14/R53,
                                              // pulled up through R50 to +5V_Boot) as a hardware
                                              // fault cutoff - Q12 is NOT independently
                                              // commandable from the AW9523; it only turns off
                                              // automatically when FAULT_CRITICAL_SUM trips.
static const uint8_t AW95XX_FAULT_SUM_INPUT_MASK = static_cast<uint8_t>(AW95XX_P06_MASK | AW95XX_P07_MASK);
static const uint8_t AW95XX_PIN_P0_0 = 0;
static const uint8_t AW95XX_PIN_P0_1 = 1;
static const uint8_t AW95XX_PIN_P0_2 = 2;
static const uint8_t AW95XX_PIN_P0_3 = 3;
static const uint8_t AW95XX_PIN_P0_4 = 4;
static const uint8_t AW95XX_PIN_P0_5 = 5;
static const uint8_t AW95XX_PIN_P0_6 = 6;
static const uint8_t AW95XX_PIN_P0_7 = 7;
static const uint8_t AW95XX_PIN_P1_0 = 8;
static const uint8_t INA3221_REG_CONFIG = 0x00;
static const uint8_t INA3221_REG_SHUNTVOLTAGE_1 = 0x01;
static const uint8_t INA3221_REG_BUSVOLTAGE_1 = 0x02;
static const uint16_t INA3221_CONFIG_CONTINUOUS = 0x7127;
static const uint8_t AHT20_CMD_SOFT_RESET = 0xBA;
static const uint8_t AHT20_CMD_INIT = 0xBE;
static const uint8_t AHT20_CMD_MEASURE = 0xAC;
static const uint8_t AHT20_STATUS_BUSY = 0x80;
static const uint8_t AHT20_STATUS_CALIBRATED = 0x08;

// W25Q128 commands (external SPI flash).
static const uint8_t CMD_RDID = 0x9F;
static const uint8_t CMD_RDSR1 = 0x05;
static const uint8_t CMD_WREN = 0x06;
static const uint8_t CMD_SECTOR_ERASE_4K = 0x20;
static const uint8_t CMD_PAGE_PROGRAM = 0x02;
static const uint8_t CMD_READ_DATA = 0x03;

static const uint32_t FLASH_TEST_ADDR = 0x001000; // dedicated bring-up test sector
static const size_t FLASH_TEST_LEN = 32;
static const uint32_t FLASH_CFG_ADDR = 0x002000; // dedicated persistent-config sector
static const uint32_t W25Q_PAGE_SIZE = 256;
static const uint32_t FLASH_CFG_MAGIC = 0x43464731; // "CFG1"
static const uint16_t FLASH_CFG_VERSION = 1;

// ── Telemetry frame constants ──────────────────────────────────────────────
static const uint8_t FRAME_SOF1 = 0xAA;
static const uint8_t FRAME_SOF2 = 0x55;
static const uint8_t FRAME_TAG = 'T';
static const uint8_t FRAME_LEN = 13;
static const size_t FRAME_SIZE = 17;
static const uint32_t TELEMETRY_PERIOD_MS = 500;  // CrowPanel link goes STALE after 1500 ms
static const uint16_t CH1_ENABLED_MIN_MV = 1000;
static const uint16_t CH2_ENABLED_MIN_MV = 1000;
static const uint16_t CH1_OVP_THRESHOLD_MV = 5500;
static const uint16_t CH2_OVP_THRESHOLD_MV = 3600;
static const uint8_t OTP_THRESHOLD_C = 75;
static const uint8_t THERMAL_WARN_THRESHOLD_C = 70;
static const uint8_t STATUS_CH1_ENABLED_MASK = 0x80;
static const uint8_t STATUS_CH2_ENABLED_MASK = 0x40;
// Reserved (#77): always 0 — no hardware CV/CC source exists on the LM2596 rails.
static const uint8_t STATUS_CH1_CV_MASK = 0x20;
static const uint8_t STATUS_CH2_CV_MASK = 0x10;
static const uint8_t STATUS_THERMAL_WARN_MASK = 0x08;
static const uint8_t PROT_CH1_OVP_MASK = 0x80;
static const uint8_t PROT_CH1_OCP_MASK = 0x40;
static const uint8_t PROT_CH2_OVP_MASK = 0x20;
static const uint8_t PROT_CH2_OCP_MASK = 0x10;
static const uint8_t PROT_CH1_OTP_MASK = 0x08;
static const uint8_t PROT_CH2_OTP_MASK = 0x04;
static const uint16_t UDI_CH1_LIMIT_MIN_MA = 0;
static const uint16_t UDI_CH1_LIMIT_MAX_MA = 3000;
static const uint16_t UDI_CH2_LIMIT_MIN_MA = 0;
static const uint16_t UDI_CH2_LIMIT_MAX_MA = 2000;
static const size_t UDI_MAX_LINE = 120;
static uint8_t frame_seq = 0;
static bool flash_test_passed = false;
static uint32_t flash_test_runs = 0;
static uint16_t g_sr_state = 0x0000;
// CH1/CH2 output state (#128). Outputs boot OFF; Unknown until confirmed.
static control_policy::ChannelState g_channel_state[2] = {control_policy::ChannelState::Unknown,
                                                           control_policy::ChannelState::Unknown};
static bool g_d9_on = false;
static uint16_t g_current_limit_ch1_mA = 2500;
static uint16_t g_current_limit_ch2_mA = 1500;
static char g_udi_line_buf[UDI_MAX_LINE + 1] = {};
static size_t g_udi_line_len = 0;
#if defined(FIRMWARE_BOARD_F405RG)
// UART4 C3 link (#148): read-only CMD: subset; replies go back to the C3.
static link_line::Assembler<UDI_MAX_LINE> g_c3_line;
static uint32_t g_c3_rx_lines = 0;
static uint32_t g_c3_err_replies = 0;
static uint32_t g_c3_overflows = 0;
#endif

struct RailCalibrationConfig {
  float voltage_gain;
  float voltage_offset_mV;
  float current_gain;
  float current_offset_mA;
};

struct PersistentConfigPayload {
  uint8_t d9_path_enabled;
  uint8_t reserved0;
  uint8_t reserved1;
  uint8_t reserved2;
  RailCalibrationConfig rail_5v;
  RailCalibrationConfig rail_3v3;
};

struct PersistentConfigRecord {
  uint32_t magic;
  uint16_t version;
  uint16_t payload_len;
  PersistentConfigPayload payload;
  uint32_t crc32;
};

enum ConfigRecoveryReason : uint8_t {
  CFGREC_UNKNOWN = 0,
  CFGREC_OK = 1,
  CFGREC_FLASH = 2,
  CFGREC_NOSIG = 3,
  CFGREC_VER = 4,
  CFGREC_LEN = 5,
  CFGREC_CRC = 6,
  CFGREC_GAIN = 7
};

static bool g_hb_print_enabled = false;
static volatile bool g_aw_int_pending = false;
static bool g_fault_sum_valid = false;
static bool g_fault_sum_active = false;
static uint32_t g_fault_sum_sample_ms = 0;
static bool g_fault_evt_valid = false;
static bool g_fault_evt_active = false;
static uint8_t g_fault_input_snapshot = 0x00;
static ConfigRecoveryReason g_cfg_recovery_reason = CFGREC_UNKNOWN;
static bool g_cfg_recovery_defaults = false;
static bool g_cfg_recovery_saved = false;

enum AwBootInitState : uint8_t {
  AW_BOOT_UNKNOWN = 0,
  AW_BOOT_SKIP = 1,
  AW_BOOT_PASS = 2,
  AW_BOOT_HOLD = 3
};

static AwBootInitState g_aw_boot_state = AW_BOOT_UNKNOWN;

static Adafruit_AW9523 g_aw;
static bool g_aw_inited = false;
#if defined(FIRMWARE_BOARD_F405RG)
static const uint8_t OUTPUT_PIXEL_COUNT = 2;
static const uint8_t OUTPUT_PIXEL_BRIGHTNESS = 16;
static const uint32_t FAULT_SAMPLE_MAX_AGE_MS = 1500;
static Adafruit_NeoPixel g_output_pixels(OUTPUT_PIXEL_COUNT, PIN_STATUS_LED, NEO_GRB + NEO_KHZ800);
static bool g_output_pixels_ready = false;
static bool g_output_pixels_rendered = false;
static uint32_t g_output_pixel_colors[OUTPUT_PIXEL_COUNT] = {};
static const uint32_t D9_HEARTBEAT_PULSE_MS = 80;
static const uint32_t D9_HEARTBEAT_OFF_RETRY_MS = 250;
static regulator_heartbeat::State g_d9_heartbeat_state;
static bool g_d9_heartbeat_write_error_logged = false;

static uint32_t outputPixelColor(uint8_t channel) {
  const led_policy::FaultState fault =
      led_policy::faultState(g_fault_sum_valid, g_fault_sum_active, g_fault_sum_sample_ms,
                             millis(), FAULT_SAMPLE_MAX_AGE_MS);
  const led_policy::Color color = led_policy::channelColor(g_channel_state[channel], fault);
  switch (color) {
    case led_policy::Color::Blue:
      return g_output_pixels.Color(0, 0, 255);
    case led_policy::Color::Green:
      return g_output_pixels.Color(0, 255, 0);
    case led_policy::Color::Amber:
      return g_output_pixels.Color(255, 80, 0);
    case led_policy::Color::Red:
      return g_output_pixels.Color(255, 0, 0);
  }
  return g_output_pixels.Color(255, 80, 0);
}

static void updateOutputPixels() {
  if (!g_output_pixels_ready) {
    return;
  }

  bool changed = !g_output_pixels_rendered;
  for (uint8_t channel = 0; channel < OUTPUT_PIXEL_COUNT; ++channel) {
    const uint32_t color = outputPixelColor(channel);
    if (!g_output_pixels_rendered || color != g_output_pixel_colors[channel]) {
      g_output_pixels.setPixelColor(channel, color);
      g_output_pixel_colors[channel] = color;
      changed = true;
    }
  }
  if (changed) {
    g_output_pixels.show();
    g_output_pixels_rendered = true;
  }
}
#endif

struct Aht20Sample {
  bool valid;
  float temp_C;
  float humidity_pct;
  uint8_t status;
};

struct Ina3221ChannelReading {
  uint16_t raw_shunt;
  uint16_t raw_bus;
  float bus_V;
  float shunt_mV;
  float current_mA;
};

struct Ina3221Reading {
  uint8_t address;
  bool present;
  Ina3221ChannelReading channel[3];
};

struct IncomingRailSample {
  bool valid;
  float bus_V;
  float current_mA;
};

Aht20Sample g_aht20 = {false, 0.0f, 0.0f, 0};
uint32_t g_aht20_sample_ms = 0;
IncomingRailSample g_incoming_rail = {false, 0.0f, 0.0f};
PersistentConfigPayload g_config = {};

bool runFlashBringupTest();
bool readAht20Now(Aht20Sample& out);
bool readIna3221(uint8_t address, Ina3221Reading& out, bool configure = true);
bool refreshIncomingRailSample();
void runShiftRegisterSelfTest();
void logHealthSummary();
bool flashD9Led(uint8_t blinks, uint16_t on_ms, uint16_t off_ms);
bool setD9PathEnabled(bool enabled);
void resetPersistentConfigDefaults();
bool savePersistentConfig(bool verbose);
bool loadPersistentConfig(bool verbose);
bool erasePersistentConfig(bool verbose);
char configRecoveryReasonCode(ConfigRecoveryReason reason);
void initPersistentConfigAtBoot();
void printPersistentConfig();
void pollUdiCommands();
#if defined(FIRMWARE_BOARD_F405RG)
void pollC3Link();
#endif
bool setRangePairEnabled(uint8_t bit, const char* label, bool enabled);
bool setQ3OnlyEnabled(bool enabled);
bool setQ9OnlyEnabled(bool enabled);
bool setD9PathEnabled(bool enabled);
bool setChannelOutput(uint8_t ch, bool on);
bool stopAllOutputs();
bool handleOutputCommand(const String& cmd, bool reply_udi);
void markChannelsUnknownForP0Mask(uint8_t mask);
void setAwP0GatePathEnabled(uint8_t mask, uint8_t pin, const char* label, bool enabled);
void setQ1PathEnabled(bool enabled);
void setQ2PathEnabled(bool enabled);
void setQ4PathEnabled(bool enabled);
void setQ5PathEnabled(bool enabled);
void runQ9ElectricalDiagnostic();
void printRangePairStates();
void runRangePairSequence();
void captureRangeSequenceSnapshot(const char* step);
bool runAwP10Heartbeat(uint8_t blinks, uint16_t on_ms, uint16_t off_ms);
bool aw95xxSetP0MaskOutputMode(uint8_t mask);
bool aw95xxWriteP0Mask(uint8_t mask, bool high, uint8_t& out_after);
bool aw95xxEnsureGpioPushPull();
void aw95xxPrintModeRegs();
bool aw95xxEnsureDriver();
void logAwP0MaskElectricalState(const char* tag, uint8_t mask, bool expected_high);
void aw95xxBootInit();
bool aw95xxApplyInterruptConfig();
void aw95xxCheckInterruptConfig();
const char* awBootStateString();
bool hasShiftRegisterLatchPin();
bool isFaultCriticalActive();
void onAw9523Interrupt();
bool serviceAw9523FaultPath(bool force = false);
bool sampleFaultSumFromAw9523();

#if defined(FIRMWARE_BOARD_F405RG)
// USB CDC re-enumerates after reset, so the host misses setup() output. Keep a
// verbatim copy for BOOTLOG to replay; capture stops when setup() returns.
static char g_boot_log[4096] = {};
static size_t g_boot_log_len = 0;
static bool g_boot_log_capturing = true;
static bool g_boot_log_truncated = false;
static runtime_budget::LoopTiming g_loop_timing;
static size_t g_painted_stack_words = 0;
static uintptr_t g_paint_bottom = 0;

extern "C" {
extern char _estack;
void* _sbrk(int incr);
}

// Free RAM left unpainted above the heap break so small post-setup()
// allocations do not immediately land in the painted region.
static const uintptr_t kStackPaintHeapGuard = 1024;

__attribute__((noinline)) static void paintMainStack() {
  const uintptr_t heap_break = reinterpret_cast<uintptr_t>(_sbrk(0));
  const uintptr_t bottom = (heap_break + kStackPaintHeapGuard + 3u) & ~static_cast<uintptr_t>(3u);
  const uintptr_t top = reinterpret_cast<uintptr_t>(&_estack);
  // Paint the free gap above the heap up to the live MSP. Mask IRQs and make
  // no calls between reading MSP and filling the memory below it.
  const uint32_t primask = __get_PRIMASK();
  __disable_irq();
  const uintptr_t sp = __get_MSP();
  if (bottom < sp && sp <= top) {
    const size_t words = (sp - bottom) / sizeof(uint32_t);
    volatile uint32_t* paint = reinterpret_cast<volatile uint32_t*>(bottom);
    for (size_t i = 0; i < words; ++i) {
      paint[i] = runtime_budget::kStackPaint;
    }
    g_paint_bottom = bottom;
    g_painted_stack_words = words;
  }
  __set_PRIMASK(primask);
}

void bootLogAppend(const char* msg) {
  if (!g_boot_log_capturing) return;
  const size_t n = strlen(msg);
  if (g_boot_log_len + n + 1 >= sizeof(g_boot_log)) {
    g_boot_log_truncated = true;
    return;
  }
  memcpy(g_boot_log + g_boot_log_len, msg, n);
  g_boot_log_len += n;
  g_boot_log[g_boot_log_len++] = '\n';
}

void replayBootLog() {
  void logConsole(const char* msg);
  logConsole("bootlog: begin (verbatim setup() output captured at boot)");
  size_t start = 0;
  for (size_t i = 0; i < g_boot_log_len; ++i) {
    if (g_boot_log[i] == '\n') {
      SerialConsole.print("bootlog| ");
      SerialConsole.write(reinterpret_cast<const uint8_t*>(g_boot_log + start), i - start);
      SerialConsole.println();
      start = i + 1;
    }
  }
  logConsole(g_boot_log_truncated ? "bootlog: end (TRUNCATED)" : "bootlog: end");
}
#endif

void logConsole(const char* msg) {
#if defined(FIRMWARE_BOARD_F405RG)
  bootLogAppend(msg);
#endif
  SerialConsole.println(msg);
}

#if defined(FIRMWARE_BOARD_F405RG)
static void logConsoleBudget() {
  char msg[100];
  if (g_painted_stack_words > 0) {
    const uintptr_t top = reinterpret_cast<uintptr_t>(&_estack);
    const uintptr_t heap_break = reinterpret_cast<uintptr_t>(_sbrk(0));
    const size_t skip_words =
        heap_break > g_paint_bottom ? (heap_break - g_paint_bottom + 3u) / sizeof(uint32_t) : 0;
    const auto scan = runtime_budget::scanStack(reinterpret_cast<const volatile uint32_t*>(g_paint_bottom),
                                                g_painted_stack_words, skip_words, top - g_paint_bottom);
    // stack_budget is the painted span; headroom is intact paint above the heap.
    snprintf(msg, sizeof(msg), "budget: stack_peak%s%luB stack_budget=%luB stack_headroom=%luB",
             scan.saturated ? ">=" : "=",
             static_cast<unsigned long>(scan.peak_bytes),
             static_cast<unsigned long>(top - g_paint_bottom),
             static_cast<unsigned long>(scan.untouched_bytes));
    logConsole(msg);
  } else {
    logConsole("budget: stack unavailable (no main stack painted)");
  }
  if (g_loop_timing.samples > 0) {
    snprintf(msg, sizeof(msg), "budget: loop_max_us=%lu loop_avg_us=%lu",
             static_cast<unsigned long>(g_loop_timing.max_us),
             static_cast<unsigned long>(g_loop_timing.averageUs()));
    logConsole(msg);
  } else {
    logConsole("budget: loop timing unavailable (no completed loops)");
  }
}
#endif

void onAw9523Interrupt() {
  g_aw_int_pending = true;
}

void formatAhtValues(const Aht20Sample& sample,
                     int32_t& t_whole,
                     int32_t& t_frac,
                     int32_t& h_whole,
                     int32_t& h_frac) {
  const int32_t t_centi = static_cast<int32_t>(sample.temp_C * 100.0f);
  const int32_t h_centi = static_cast<int32_t>(sample.humidity_pct * 100.0f);
  t_whole = t_centi / 100;
  t_frac = t_centi >= 0 ? (t_centi % 100) : -(t_centi % 100);
  h_whole = h_centi / 100;
  h_frac = h_centi >= 0 ? (h_centi % 100) : -(h_centi % 100);
}

void formatFixedValue(float value, uint32_t scale, uint8_t digits, char* out, size_t out_len) {
  const bool negative = value < 0.0f;
  const float abs_value = negative ? -value : value;
  const uint32_t scaled = static_cast<uint32_t>(abs_value * static_cast<float>(scale) + 0.5f);
  const uint32_t whole = scaled / scale;
  const uint32_t frac = scaled % scale;

  snprintf(out,
           out_len,
           "%s%lu.%0*lu",
           negative ? "-" : "",
           static_cast<unsigned long>(whole),
           static_cast<int>(digits),
           static_cast<unsigned long>(frac));
}

void formatVoltageValue(float value, char* out, size_t out_len) {
  formatFixedValue(value, 1000, 3, out, out_len);
}

void formatCurrentValue(float value, char* out, size_t out_len) {
  formatFixedValue(value, 100, 2, out, out_len);
}

bool parseFloatToken(const char* token, float& out_value) {
  if (token == nullptr || *token == '\0') {
    return false;
  }

  size_t i = 0;
  bool negative = false;
  if (token[i] == '+' || token[i] == '-') {
    negative = token[i] == '-';
    ++i;
  }

  uint32_t whole = 0;
  uint32_t frac = 0;
  uint32_t frac_div = 1;
  bool has_digit = false;
  bool seen_dot = false;

  for (; token[i] != '\0'; ++i) {
    const char ch = token[i];
    if (ch == '.') {
      if (seen_dot) {
        return false;
      }
      seen_dot = true;
      continue;
    }
    if (ch < '0' || ch > '9') {
      return false;
    }

    has_digit = true;
    const uint8_t digit = static_cast<uint8_t>(ch - '0');
    if (!seen_dot) {
      whole = (whole * 10u) + digit;
    } else {
      // Limit precision to keep arithmetic bounded and predictable.
      if (frac_div < 1000000u) {
        frac = (frac * 10u) + digit;
        frac_div *= 10u;
      }
    }
  }

  if (!has_digit) {
    return false;
  }

  out_value = static_cast<float>(whole) +
              (frac_div > 1u ? static_cast<float>(frac) / static_cast<float>(frac_div) : 0.0f);
  if (negative) {
    out_value = -out_value;
  }
  return true;
}

bool parseCalsetCommand(const String& cmd,
                        char* rail_token,
                        size_t rail_token_len,
                        float& v_gain,
                        float& v_off_mV,
                        float& i_gain,
                        float& i_off_mA) {
  if (rail_token == nullptr || rail_token_len == 0) {
    return false;
  }

  char line[UDI_MAX_LINE + 1] = {0};
  strncpy(line, cmd.c_str(), UDI_MAX_LINE);
  line[UDI_MAX_LINE] = '\0';

  char* ctx = nullptr;
  char* token = strtok_r(line, " ", &ctx);
  if (token == nullptr || strcmp(token, "CALSET") != 0) {
    return false;
  }

  const char* rail = strtok_r(nullptr, " ", &ctx);
  const char* vg = strtok_r(nullptr, " ", &ctx);
  const char* vo = strtok_r(nullptr, " ", &ctx);
  const char* ig = strtok_r(nullptr, " ", &ctx);
  const char* io = strtok_r(nullptr, " ", &ctx);
  const char* extra = strtok_r(nullptr, " ", &ctx);

  if (rail == nullptr || vg == nullptr || vo == nullptr || ig == nullptr || io == nullptr || extra != nullptr) {
    return false;
  }

  strncpy(rail_token, rail, rail_token_len - 1);
  rail_token[rail_token_len - 1] = '\0';

  return parseFloatToken(vg, v_gain) &&
         parseFloatToken(vo, v_off_mV) &&
         parseFloatToken(ig, i_gain) &&
         parseFloatToken(io, i_off_mA);
}

float applyVoltageCalibration(float raw_bus_v, const RailCalibrationConfig& cal) {
  const float raw_mV = raw_bus_v * 1000.0f;
  const float corrected_mV = (raw_mV * cal.voltage_gain) + cal.voltage_offset_mV;
  return corrected_mV / 1000.0f;
}

float applyCurrentCalibration(float raw_mA, const RailCalibrationConfig& cal) {
  return (raw_mA * cal.current_gain) + cal.current_offset_mA;
}

const RailCalibrationConfig& calibrationForRail(uint8_t address) {
  if (address == INA3221_ADDR_5V) {
    return g_config.rail_5v;
  }
  return g_config.rail_3v3;
}

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= static_cast<uint32_t>(data[i]);
    for (uint8_t bit = 0; bit < 8; ++bit) {
      const uint32_t mask = 0u - (crc & 1u);
      crc = (crc >> 1) ^ (0xEDB88320u & mask);
    }
  }
  return ~crc;
}

void printCommandHelp() {
#if defined(FIRMWARE_BOARD_F405RG)
  logConsole("cmd core: HELP DIAG CALSHOW CFGSHOW CALSET CFGSAVE CFGLOAD CFGRESET CFGERASE");
  logConsole("d9: automatic AW9523 communication heartbeat; D9ON/D9OFF disabled");
#else
  logConsole("cmd core: HELP DIAG D9ON D9OFF CALSHOW CFGSHOW CALSET CFGSAVE CFGLOAD CFGRESET CFGERASE");
#endif
#if defined(FIRMWARE_BOARD_F405RG)
  logConsole("cmd usb: BOOTLOG (replay setup() output missed during USB enumeration)");
  logConsole("cmd usb: CLOCK (active PLL source)");
  logConsole("cmd usb: BUDGET (main-stack high-water and loop timing)");
  logConsole("cmd usb: C3 (UART4 link counters)");
  logConsole("c3 link (UART4, read-only): CMD:PING ; CMD:ECHO <text> ; CMD:GET CLOCK|OUTPUT|STATE|ILIM CH1|CH2");
#endif
#if STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  logConsole("cmd bench: FTEST AHTNOW AHTRESET SRTEST D9FLASH HBON HBOFF Q1/2/3/4/5/9ON/OFF Q39ON/OFF Q612ON/OFF QSTATE QSEQ INAPROBE INANOW INARAILS INADIAG AWPROBE AWMODE AWHB AWP10ON AWP10OFF Q9DIAG FAULTDIAG INTDIAG");
#endif
  logConsole("udi: CMD:OUTPUT CH1|CH2 ON|OFF ; CMD:STOP ALL ; CMD:GET OUTPUT|STATE|CFGREC|ILIM CH1|CH2 ; CMD:ILIM CH1|CH2 <mA>");
  logConsole("console: CMD:OUTPUT/STOP ALL/GET OUTPUT also accepted here");
}

bool isBenchOnlyCommandName(const String& cmd) {
  return cmd == "FTEST" || cmd == "AHTNOW" || cmd == "AHTRESET" || cmd == "SRTEST" || cmd == "D9FLASH" ||
         cmd == "HBON" || cmd == "HBOFF" || cmd == "Q1ON" || cmd == "Q1OFF" || cmd == "Q2ON" || cmd == "Q2OFF" ||
         cmd == "Q3ON" || cmd == "Q3OFF" || cmd == "Q4ON" || cmd == "Q4OFF" || cmd == "Q5ON" || cmd == "Q5OFF" ||
         cmd == "Q9ON" || cmd == "Q9OFF" || cmd == "Q39ON" || cmd == "Q39OFF" || cmd == "Q612ON" ||
         cmd == "Q612OFF" || cmd == "QSTATE" || cmd == "QSEQ" || cmd == "INAPROBE" || cmd == "INANOW" ||
         cmd == "INARAILS" || cmd == "INADIAG" || cmd == "AWPROBE" || cmd == "AWMODE" || cmd == "AWHB" ||
         cmd == "AWP10ON" || cmd == "AWP10OFF" || cmd == "Q9DIAG" || cmd == "FAULTDIAG" ||
         cmd == "INTDIAG";
}

bool i2cPing(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

bool i2cWriteReg16(uint8_t address, uint8_t reg, uint16_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(static_cast<uint8_t>((value >> 8) & 0xFF));
  Wire.write(static_cast<uint8_t>(value & 0xFF));
  return Wire.endTransmission() == 0;
}

bool i2cWriteReg8(uint8_t address, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool i2cReadReg8(uint8_t address, uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(static_cast<int>(address), 1) != 1) {
    return false;
  }
  value = static_cast<uint8_t>(Wire.read());
  return true;
}

bool i2cReadReg16(uint8_t address, uint8_t reg, uint16_t& value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(static_cast<int>(address), 2) != 2) {
    return false;
  }
  value = (static_cast<uint16_t>(Wire.read()) << 8) | static_cast<uint16_t>(Wire.read());
  return true;
}

float inaBusVoltageV(uint16_t raw) {
  const int16_t signed_value = static_cast<int16_t>(raw) >> 3;
  return static_cast<float>(signed_value) * 0.008f;
}

float inaShuntMillivolts(uint16_t raw) {
  const int16_t signed_value = static_cast<int16_t>(raw) >> 3;
  return static_cast<float>(signed_value) * 0.04f;
}

// Design shunts (Rev-C regulator netlist, operator-confirmed installed values):
// channel 1 = HIGH range R7/R37 20 mOhm, channel 2 = LOW range R19/R45 200 mOhm.
// The 0x41 channel-3 incoming monitor keeps its earlier empirical 18 mOhm (R64 is
// 10 mOhm by design). Board copper between shunt and INA sense pins adds a few
// mOhm; correct that with per-rail CALSET current gain, not here.
float inaShuntOhmsFor(uint8_t address, int channel_index) {
  if (address == INA3221_ADDR_3V3 && channel_index == 2) {
    return 0.018f;
  }
  return channel_index == 0 ? 0.020f : 0.200f;
}

bool initIna3221(uint8_t address) {
  return i2cWriteReg16(address, INA3221_REG_CONFIG, INA3221_CONFIG_CONTINUOUS);
}

bool readIna3221(uint8_t address, Ina3221Reading& out, bool configure) {
  out.address = address;
  out.present = false;

  if (!i2cPing(address)) {
    return false;
  }
  if (configure && !initIna3221(address)) {
    return false;
  }

  for (int channel = 0; channel < 3; channel++) {
    const uint8_t shunt_reg = INA3221_REG_SHUNTVOLTAGE_1 + static_cast<uint8_t>(channel * 2);
    const uint8_t bus_reg = INA3221_REG_BUSVOLTAGE_1 + static_cast<uint8_t>(channel * 2);
    uint16_t raw_shunt = 0;
    uint16_t raw_bus = 0;
    if (!i2cReadReg16(address, shunt_reg, raw_shunt)) {
      return false;
    }
    if (!i2cReadReg16(address, bus_reg, raw_bus)) {
      return false;
    }

    out.channel[channel].raw_shunt = raw_shunt;
    out.channel[channel].raw_bus = raw_bus;
    out.channel[channel].bus_V = inaBusVoltageV(raw_bus);
    out.channel[channel].shunt_mV = inaShuntMillivolts(raw_shunt);
    out.channel[channel].current_mA = out.channel[channel].shunt_mV / inaShuntOhmsFor(address, channel);
  }

  out.present = true;
  return true;
}

bool refreshIncomingRailSample() {
  Ina3221Reading ina_3v3 = {};
  if (!readIna3221(INA3221_ADDR_3V3, ina_3v3)) {
    g_incoming_rail.valid = false;
    return false;
  }

  g_incoming_rail.valid = true;
  g_incoming_rail.bus_V = ina_3v3.channel[2].bus_V;
  g_incoming_rail.current_mA = ina_3v3.channel[2].current_mA;
  return true;
}

void printInaProbeSummary() {
  char msg[96];
  const bool found_5v = i2cPing(INA3221_ADDR_5V);
  const bool found_3v3 = i2cPing(INA3221_ADDR_3V3);
  snprintf(msg,
           sizeof(msg),
           "ina: 0x40=%s 0x41=%s",
           found_5v ? "ACK" : "MISS",
           found_3v3 ? "ACK" : "MISS");
  logConsole(msg);
}

void printAw95xxProbeSummary() {
  bool found_any = false;
  char msg[96];

  for (uint8_t addr = AW95XX_ADDR_MIN; addr <= AW95XX_ADDR_MAX; addr++) {
    if (i2cPing(addr)) {
      snprintf(msg,
               sizeof(msg),
               "aw95xx: candidate ACK at 0x%02X",
               addr);
      logConsole(msg);
      found_any = true;
    }
  }

  if (!found_any) {
    logConsole("aw95xx: no ACK in 0x58-0x5B");
  }
}

bool aw95xxSetP10OutputMode(uint8_t& saved_cfg, uint8_t& saved_out) {
  if (!aw95xxEnsureGpioPushPull()) {
    return false;
  }

  g_aw.pinMode(AW95XX_PIN_P1_0, OUTPUT);

  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P1, saved_cfg)) {
    return false;
  }
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_OUTPUT_P1, saved_out)) {
    return false;
  }

  const uint8_t new_cfg = static_cast<uint8_t>(saved_cfg & ~AW95XX_P10_MASK); // 0=output
  return i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P1, new_cfg);
}

bool aw95xxSetP0MaskOutputMode(uint8_t mask) {
  if (!aw95xxEnsureGpioPushPull()) {
    return false;
  }

  if (mask & AW95XX_P00_MASK) g_aw.pinMode(AW95XX_PIN_P0_0, OUTPUT);
  if (mask & AW95XX_P01_MASK) g_aw.pinMode(AW95XX_PIN_P0_1, OUTPUT);
  if (mask & AW95XX_P02_MASK) g_aw.pinMode(AW95XX_PIN_P0_2, OUTPUT);
  if (mask & AW95XX_P03_MASK) g_aw.pinMode(AW95XX_PIN_P0_3, OUTPUT);
  if (mask & AW95XX_P04_MASK) g_aw.pinMode(AW95XX_PIN_P0_4, OUTPUT);
  if (mask & AW95XX_P05_MASK) g_aw.pinMode(AW95XX_PIN_P0_5, OUTPUT);

  uint8_t cfg_reg = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, cfg_reg)) {
    return false;
  }

  const uint8_t new_cfg = static_cast<uint8_t>(cfg_reg & ~mask); // 0=output
  return i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, new_cfg);
}

bool aw95xxWriteP0Mask(uint8_t mask, bool high, uint8_t& out_after) {
  if (!aw95xxEnsureGpioPushPull()) {
    return false;
  }

  const uint8_t level = high ? HIGH : LOW;
  if (mask & AW95XX_P00_MASK) g_aw.digitalWrite(AW95XX_PIN_P0_0, level);
  if (mask & AW95XX_P01_MASK) g_aw.digitalWrite(AW95XX_PIN_P0_1, level);
  if (mask & AW95XX_P02_MASK) g_aw.digitalWrite(AW95XX_PIN_P0_2, level);
  if (mask & AW95XX_P03_MASK) g_aw.digitalWrite(AW95XX_PIN_P0_3, level);
  if (mask & AW95XX_P04_MASK) g_aw.digitalWrite(AW95XX_PIN_P0_4, level);
  if (mask & AW95XX_P05_MASK) g_aw.digitalWrite(AW95XX_PIN_P0_5, level);

  uint8_t out_reg = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_OUTPUT_P0, out_reg)) {
    return false;
  }
  out_after = out_reg;
  return true;
}

void logAwP0MaskElectricalState(const char* tag, uint8_t mask, bool expected_high) {
  uint8_t p0_out = 0;
  uint8_t p0_in = 0;
  uint8_t p0_cfg = 0;

  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_OUTPUT_P0, p0_out) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INPUT_P0, p0_in) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, p0_cfg)) {
    logConsole("aw95xx diag: failed reading P0 output/input/config registers");
    return;
  }

  const unsigned want = expected_high ? 1u : 0u;
  const unsigned out_bit = (p0_out & mask) ? 1u : 0u;
  const unsigned in_bit = (p0_in & mask) ? 1u : 0u;
  const unsigned is_out = (p0_cfg & mask) ? 0u : 1u;

  char msg[176];
  snprintf(msg,
           sizeof(msg),
           "awdiag %s want=%u out=%u in=%u dir=%s o=0x%02X i=0x%02X c=0x%02X",
           tag,
           want,
           out_bit,
           in_bit,
           is_out ? "OUT" : "IN",
           static_cast<unsigned>(p0_out),
           static_cast<unsigned>(p0_in),
           static_cast<unsigned>(p0_cfg));
  logConsole(msg);

  if (is_out == 0u) {
    logConsole("aw95xx diag: pin not configured as output");
    return;
  }

  if ((out_bit == want) && (in_bit != want)) {
    logConsole("awdiag: out/in mismatch (check pull/load)");
  }
}

bool aw95xxEnsureDriver() {
  if (g_aw_inited) {
    return true;
  }

  if (!g_aw.begin(AW95XX_ADDR_ACTIVE, &Wire)) {
    return false;
  }

  g_aw_inited = true;
  return true;
}

bool aw95xxEnsureGpioPushPull() {
  if (!aw95xxEnsureDriver()) {
    return false;
  }

  // Adafruit driver API: false = push-pull for port0.
  g_aw.openDrainPort0(false);
  g_aw.pinMode(AW95XX_PIN_P0_0, OUTPUT);
  g_aw.pinMode(AW95XX_PIN_P0_1, OUTPUT);
  g_aw.pinMode(AW95XX_PIN_P0_2, OUTPUT);
  g_aw.pinMode(AW95XX_PIN_P0_3, OUTPUT);
  g_aw.pinMode(AW95XX_PIN_P0_4, OUTPUT);
  g_aw.pinMode(AW95XX_PIN_P0_5, OUTPUT);
  g_aw.pinMode(AW95XX_PIN_P0_6, INPUT);
  g_aw.pinMode(AW95XX_PIN_P0_7, INPUT);
  g_aw.pinMode(AW95XX_PIN_P1_0, OUTPUT);

  uint8_t gcr = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_GCR, gcr)) {
    return false;
  }

  // Datasheet + Adafruit driver behavior: bit set = push-pull, bit clear = open-drain.
  const uint8_t gcr_push_pull = static_cast<uint8_t>(gcr | AW95XX_GCR_PORT_MODE_BIT);
  if (!i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_GCR, gcr_push_pull)) {
    return false;
  }

  uint8_t gcr_after = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_GCR, gcr_after)) {
    return false;
  }
  if ((gcr_after & AW95XX_GCR_PORT_MODE_BIT) == 0) {
    return false;
  }

  // Force both ports into GPIO mode (set LED mode bits high).
  if (!i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_LED_MODE_P0, 0xFF)) {
    return false;
  }
  if (!i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_LED_MODE_P1, 0xFF)) {
    return false;
  }

  // Enforce board policy from bench findings:
  // P0.0..P0.5 are control outputs, P0.6..P0.7 are input lines.
  if (!i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, AW95XX_CFG_P0_POLICY)) {
    return false;
  }

  return true;
}

void aw95xxPrintModeRegs() {
  if (!i2cPing(AW95XX_ADDR_ACTIVE)) {
    logConsole("aw95xx: 0x58 not responding");
    return;
  }

  uint8_t gcr = 0;
  uint8_t cfg_p0 = 0;
  uint8_t cfg_p1 = 0;
  uint8_t mode_p0 = 0;
  uint8_t mode_p1 = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_GCR, gcr) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, cfg_p0) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P1, cfg_p1) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_LED_MODE_P0, mode_p0) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_LED_MODE_P1, mode_p1)) {
    logConsole("aw95xx: failed reading mode registers");
    return;
  }

  char msg[192];
  snprintf(msg,
           sizeof(msg),
           "awmode gcr=0x%02X(%s) c0=0x%02X c1=0x%02X m0=0x%02X m1=0x%02X",
           static_cast<unsigned>(gcr),
           (gcr & AW95XX_GCR_PORT_MODE_BIT) ? "pp" : "od",
           static_cast<unsigned>(cfg_p0),
           static_cast<unsigned>(cfg_p1),
           static_cast<unsigned>(mode_p0),
           static_cast<unsigned>(mode_p1));
  logConsole(msg);

  if (cfg_p0 != AW95XX_CFG_P0_POLICY) {
    char warn[96];
    snprintf(warn,
             sizeof(warn),
             "aw95xx warn: CFG_P0 policy mismatch (expected 0x%02X)",
             static_cast<unsigned>(AW95XX_CFG_P0_POLICY));
    logConsole(warn);
  }
}

bool aw95xxWriteP10(bool high) {
  if (!aw95xxEnsureGpioPushPull()) {
    return false;
  }

  g_aw.pinMode(AW95XX_PIN_P1_0, OUTPUT);
  g_aw.digitalWrite(AW95XX_PIN_P1_0, high ? HIGH : LOW);

  uint8_t out_reg = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_OUTPUT_P1, out_reg)) {
    return false;
  }

  const bool bit_set = (out_reg & AW95XX_P10_MASK) != 0;
  return bit_set == high;
}

#if defined(FIRMWARE_BOARD_F405RG)
static void updateD9Heartbeat(bool communication_succeeded) {
  const uint32_t now_ms = millis();
  const regulator_heartbeat::Action action = regulator_heartbeat::nextAction(
      g_d9_heartbeat_state, communication_succeeded, now_ms, D9_HEARTBEAT_PULSE_MS,
      D9_HEARTBEAT_OFF_RETRY_MS);
  if (action == regulator_heartbeat::Action::None) {
    return;
  }

  const bool high = action == regulator_heartbeat::Action::SetHigh;
  const bool write_ok = aw95xxWriteP10(high);
  regulator_heartbeat::recordWrite(g_d9_heartbeat_state, action, write_ok, now_ms);
  if (!write_ok) {
    if (!g_d9_heartbeat_write_error_logged) {
      logConsole("d9: heartbeat P1.0 write failed; LED state unknown");
      g_d9_heartbeat_write_error_logged = true;
    }
  } else {
    g_d9_heartbeat_write_error_logged = false;
  }
}
#endif

struct AwP10HardwareBackend {
  uint8_t saved_cfg = 0;
  uint8_t saved_out = 0;

  bool present() { return i2cPing(AW95XX_ADDR_ACTIVE); }
  bool enterOutputMode() { return aw95xxSetP10OutputMode(saved_cfg, saved_out); }
  bool write(bool high) { return aw95xxWriteP10(high); }
  bool restore() {
    const bool out_ok = i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_OUTPUT_P1, saved_out);
    const bool cfg_ok = i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P1, saved_cfg);
    return out_ok && cfg_ok;
  }
  void wait(uint16_t ms) { delay(ms); }
  void log(const char* msg) { logConsole(msg); }
};

bool runAwP10Heartbeat(uint8_t blinks, uint16_t on_ms, uint16_t off_ms) {
  AwP10HardwareBackend hw;
  return aw_p10::runHeartbeatIfPresent(hw, blinks, on_ms, off_ms);
}

void printInaReading(const Ina3221Reading& reading, const char* label) {
  char msg[128];
  char ch1_v[16], ch1_i[16], ch2_v[16], ch2_i[16], ch3_v[16], ch3_i[16];
  formatVoltageValue(reading.channel[0].bus_V, ch1_v, sizeof(ch1_v));
  formatCurrentValue(reading.channel[0].current_mA, ch1_i, sizeof(ch1_i));
  formatVoltageValue(reading.channel[1].bus_V, ch2_v, sizeof(ch2_v));
  formatCurrentValue(reading.channel[1].current_mA, ch2_i, sizeof(ch2_i));
  formatVoltageValue(reading.channel[2].bus_V, ch3_v, sizeof(ch3_v));
  formatCurrentValue(reading.channel[2].current_mA, ch3_i, sizeof(ch3_i));
  snprintf(msg,
           sizeof(msg),
           "ina %s 0x%02X: CH1 %sV %smA | CH2 %sV %smA | CH3 %sV %smA",
           label,
           reading.address,
           ch1_v,
           ch1_i,
           ch2_v,
           ch2_i,
           ch3_v,
           ch3_i);
  logConsole(msg);
}

void printInaRailsSummary(const Ina3221Reading* ina_5v, const Ina3221Reading* ina_3v3) {
  if (ina_5v != nullptr) {
    char msg_5v[128];
    char hi_v[16], hi_i[16], lo_v[16], lo_i[16];
    formatVoltageValue(ina_5v->channel[0].bus_V, hi_v, sizeof(hi_v));
    formatCurrentValue(ina_5v->channel[0].current_mA, hi_i, sizeof(hi_i));
    formatVoltageValue(ina_5v->channel[1].bus_V, lo_v, sizeof(lo_v));
    formatCurrentValue(ina_5v->channel[1].current_mA, lo_i, sizeof(lo_i));
    snprintf(msg_5v,
             sizeof(msg_5v),
             "rail 5V: hi %sV %smA | lo %sV %smA",
             hi_v,
             hi_i,
             lo_v,
             lo_i);
    logConsole(msg_5v);
  } else {
    logConsole("rail 5V: INA 0x40 unavailable");
  }

  if (ina_3v3 != nullptr) {
    char msg_3v3[144];
    char hi_v[16], hi_i[16], lo_v[16], lo_i[16], in_v[16], in_i[16];
    formatVoltageValue(ina_3v3->channel[0].bus_V, hi_v, sizeof(hi_v));
    formatCurrentValue(ina_3v3->channel[0].current_mA, hi_i, sizeof(hi_i));
    formatVoltageValue(ina_3v3->channel[1].bus_V, lo_v, sizeof(lo_v));
    formatCurrentValue(ina_3v3->channel[1].current_mA, lo_i, sizeof(lo_i));
    formatVoltageValue(ina_3v3->channel[2].bus_V, in_v, sizeof(in_v));
    formatCurrentValue(ina_3v3->channel[2].current_mA, in_i, sizeof(in_i));
    snprintf(msg_3v3,
             sizeof(msg_3v3),
             "rail 3V3: hi %sV %smA | lo %sV %smA | in %sV %smA",
             hi_v,
             hi_i,
             lo_v,
             lo_i,
             in_v,
             in_i);
    logConsole(msg_3v3);
    logConsole("rail note: 0x41 CH3 is incoming rail monitor on this rev.");
  } else {
    logConsole("rail 3V3: INA 0x41 unavailable");
  }
}

void printInaRawDiagnostics() {
  const uint8_t addresses[] = {INA3221_ADDR_5V, INA3221_ADDR_3V3};

  for (size_t device = 0; device < (sizeof(addresses) / sizeof(addresses[0])); ++device) {
    const uint8_t address = addresses[device];
    if (!i2cPing(address)) {
      char msg[48];
      snprintf(msg, sizeof(msg), "ina raw 0x%02X: no ACK", address);
      logConsole(msg);
      continue;
    }

    for (int channel = 0; channel < 3; ++channel) {
      const uint8_t shunt_reg = INA3221_REG_SHUNTVOLTAGE_1 + static_cast<uint8_t>(channel * 2);
      const uint8_t bus_reg = INA3221_REG_BUSVOLTAGE_1 + static_cast<uint8_t>(channel * 2);
      uint16_t raw_shunt = 0;
      uint16_t raw_bus = 0;
      const bool shunt_ok = i2cReadReg16(address, shunt_reg, raw_shunt);
      const bool bus_ok = i2cReadReg16(address, bus_reg, raw_bus);

      if (!shunt_ok || !bus_ok) {
        char msg[96];
        snprintf(msg,
                 sizeof(msg),
                 "ina raw 0x%02X CH%d read fail sh=0x%02X(%s) bus=0x%02X(%s)",
                 address,
                 channel + 1,
                 static_cast<unsigned>(shunt_reg),
                 shunt_ok ? "OK" : "ERR",
                 static_cast<unsigned>(bus_reg),
                 bus_ok ? "OK" : "ERR");
        logConsole(msg);
        continue;
      }

      const int16_t shunt_counts = static_cast<int16_t>(raw_shunt) >> 3;
      const float shunt_mV = inaShuntMillivolts(raw_shunt);
      const float bus_V = inaBusVoltageV(raw_bus);
      const float shunt_ohms = inaShuntOhmsFor(address, channel);
      const float current_mA = shunt_mV / shunt_ohms;

      char shunt_mv[16], bus_v[16], msg[160];
      formatFixedValue(shunt_mV, 1000, 3, shunt_mv, sizeof(shunt_mv));
      formatVoltageValue(bus_V, bus_v, sizeof(bus_v));
      snprintf(msg,
               sizeof(msg),
               "ina raw 0x%02X CH%d shunt=0x%04X(%d) %smV bus=0x%04X %sV Rused=%dmOhm Icalc=%dmA",
               address,
               channel + 1,
               static_cast<unsigned>(raw_shunt),
               static_cast<int>(shunt_counts),
               shunt_mv,
               static_cast<unsigned>(raw_bus),
               bus_v,
               static_cast<int>(shunt_ohms * 1000.0f + 0.5f),
               static_cast<int>(current_mA + (current_mA >= 0.0f ? 0.5f : -0.5f)));
      logConsole(msg);
    }
  }

  char vg[20], vo[20], ig[20], io[20], msg[128];
  formatFixedValue(g_config.rail_5v.voltage_gain, 100000, 5, vg, sizeof(vg));
  formatFixedValue(g_config.rail_5v.voltage_offset_mV, 100, 2, vo, sizeof(vo));
  formatFixedValue(g_config.rail_5v.current_gain, 100000, 5, ig, sizeof(ig));
  formatFixedValue(g_config.rail_5v.current_offset_mA, 100, 2, io, sizeof(io));
  snprintf(msg, sizeof(msg), "cal 5V vg=%s voff_mV=%s ig=%s ioff_mA=%s", vg, vo, ig, io);
  logConsole(msg);

  formatFixedValue(g_config.rail_3v3.voltage_gain, 100000, 5, vg, sizeof(vg));
  formatFixedValue(g_config.rail_3v3.voltage_offset_mV, 100, 2, vo, sizeof(vo));
  formatFixedValue(g_config.rail_3v3.current_gain, 100000, 5, ig, sizeof(ig));
  formatFixedValue(g_config.rail_3v3.current_offset_mA, 100, 2, io, sizeof(io));
  snprintf(msg, sizeof(msg), "cal 3V3 vg=%s voff_mV=%s ig=%s ioff_mA=%s", vg, vo, ig, io);
  logConsole(msg);
}

void sendUdiAck(const char* payload) {
  SerialU3.print("ACK:");
  SerialU3.println(payload);
}

void sendUdiErr(const char* payload) {
  SerialU3.print("ERR:");
  SerialU3.println(payload);
}

void sendUdiEvt(const char* payload) {
  SerialU3.print("EVT:");
  SerialU3.println(payload);
}

// GET payload formatters shared by the UDI and C3 links.
void formatOutputAck(char* buf, size_t len) {
  snprintf(buf, len, "OUTPUT CH1=%s CH2=%s",
           control_policy::channelStateName(g_channel_state[0]),
           control_policy::channelStateName(g_channel_state[1]));
}

void formatStateAck(char* buf, size_t len) {
  const char* fault_state = "NA";
  if (g_fault_sum_valid) {
    fault_state = g_fault_sum_active ? "TRIP" : "OK";
  }
#if defined(FIRMWARE_BOARD_F405RG)
  const char* d9_state = "HB";
#else
  const char* d9_state = g_d9_on ? "ON" : "OFF";
#endif
  snprintf(buf,
           len,
           "STATE CH1=%s CH2=%s D9=%s F=%s",
           control_policy::channelStateName(g_channel_state[0]),
           control_policy::channelStateName(g_channel_state[1]),
           d9_state,
           fault_state);
}

void formatIlimAck(char* buf, size_t len, unsigned ch) {
  const uint16_t mA = (ch == 1) ? g_current_limit_ch1_mA : g_current_limit_ch2_mA;
  snprintf(buf, len, "ILIM CH%u %u", ch, static_cast<unsigned>(mA));
}

void handleUdiCommandLine(const String& line_in) {
  String line = line_in;
  line.trim();
  if (line.length() == 0) return;

  if (!line.startsWith("CMD:")) {
    sendUdiErr("FORMAT need CMD:");
    return;
  }

  String cmd = line.substring(4);
  cmd.trim();
  cmd.toUpperCase();
  if (cmd.length() == 0) {
    sendUdiErr("FORMAT empty CMD");
    return;
  }

  if (handleOutputCommand(cmd, true)) {
    return;
  }

  if (cmd == "GET STATE") {
    char ack_msg[120];
    formatStateAck(ack_msg, sizeof(ack_msg));
    sendUdiAck(ack_msg);
    return;
  }

  if (cmd == "GET CFGREC") {
    char ack_msg[48];
    snprintf(ack_msg,
             sizeof(ack_msg),
             "CFGREC R=%c D=%u S=%u",
             configRecoveryReasonCode(g_cfg_recovery_reason),
             g_cfg_recovery_defaults ? 1u : 0u,
             g_cfg_recovery_saved ? 1u : 0u);
    sendUdiAck(ack_msg);
    return;
  }

  if (cmd == "GET ILIM CH1") {
    char ack_msg[40];
    formatIlimAck(ack_msg, sizeof(ack_msg), 1);
    sendUdiAck(ack_msg);
    return;
  }

  if (cmd == "GET ILIM CH2") {
    char ack_msg[40];
    formatIlimAck(ack_msg, sizeof(ack_msg), 2);
    sendUdiAck(ack_msg);
    return;
  }

  char channel_token[8] = {0};
  int limit_mA = -1;
  if (sscanf(cmd.c_str(), "ILIM %7s %d", channel_token, &limit_mA) == 2) {
    if (limit_mA < 0) {
      sendUdiErr("ILIM mA >=0");
      return;
    }

    uint16_t* target_limit = nullptr;
    uint16_t min_mA = 0;
    uint16_t max_mA = 0;
    if (strcmp(channel_token, "CH1") == 0) {
      target_limit = &g_current_limit_ch1_mA;
      min_mA = UDI_CH1_LIMIT_MIN_MA;
      max_mA = UDI_CH1_LIMIT_MAX_MA;
    } else if (strcmp(channel_token, "CH2") == 0) {
      target_limit = &g_current_limit_ch2_mA;
      min_mA = UDI_CH2_LIMIT_MIN_MA;
      max_mA = UDI_CH2_LIMIT_MAX_MA;
    } else {
      sendUdiErr("ILIM ch CH1|CH2");
      return;
    }

    if (limit_mA < static_cast<int>(min_mA) || limit_mA > static_cast<int>(max_mA)) {
      char msg[64];
      snprintf(msg,
               sizeof(msg),
               "ILIM %s range %u..%u mA",
               channel_token,
               static_cast<unsigned>(min_mA),
               static_cast<unsigned>(max_mA));
      sendUdiErr(msg);
      return;
    }

    *target_limit = static_cast<uint16_t>(limit_mA);

    char ack_msg[40];
    snprintf(ack_msg,
             sizeof(ack_msg),
             "ILIM %s %u",
             channel_token,
             static_cast<unsigned>(*target_limit));
    sendUdiAck(ack_msg);

    char evt_msg[48];
    snprintf(evt_msg,
             sizeof(evt_msg),
             "ILIM %s %u mA",
             channel_token,
             static_cast<unsigned>(*target_limit));
    sendUdiEvt(evt_msg);
    return;
  }

  sendUdiErr("UNKNOWN CMD");
}

void handleCommand(const String& cmd_in) {
  String cmd = cmd_in;
  cmd.trim();
  cmd.toUpperCase();
  if (cmd.length() == 0) return;

  if (cmd == "HELP") {
    printCommandHelp();
    return;
  }

#if defined(FIRMWARE_BOARD_F405RG)
  if (cmd == "BOOTLOG") {
    replayBootLog();
    return;
  }
  if (cmd == "CLOCK") {
    logConsole(f405_clock::readStatus().line);
    return;
  }
  if (cmd == "BUDGET") {
    logConsoleBudget();
    return;
  }
  if (cmd == "C3") {
    char msg[96];
    snprintf(msg, sizeof(msg), "c3: rx_lines=%lu err_replies=%lu overflows=%lu",
             static_cast<unsigned long>(g_c3_rx_lines),
             static_cast<unsigned long>(g_c3_err_replies),
             static_cast<unsigned long>(g_c3_overflows));
    logConsole(msg);
    return;
  }
#endif

  // Output commands use the same contract as the CrowPanel link (replies go to the console).
  if (cmd.startsWith("CMD:")) {
    String out_cmd = cmd.substring(4);
    out_cmd.trim();
    if (!handleOutputCommand(out_cmd, false)) {
      logConsole("output: unknown CMD (console accepts OUTPUT CH1|CH2 ON|OFF, STOP ALL, GET OUTPUT)");
    }
    return;
  }

#if STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  if (cmd == "FTEST") {
    flash_test_runs++;
    char run_msg[48];
    snprintf(run_msg, sizeof(run_msg), "flash: manual test run #%lu", static_cast<unsigned long>(flash_test_runs));
    logConsole(run_msg);
    flash_test_passed = runFlashBringupTest();
    return;
  }
#endif

  if (cmd == "DIAG") {
    logConsole((PIN_FAULT_CRITICAL_SUM >= 0) ? "diag:fault-gpio" : "diag:fault-awint");
    logHealthSummary();
    return;
  }

#if STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  if (cmd == "AHTNOW") {
    Aht20Sample sample;
    if (readAht20Now(sample)) {
      g_aht20 = sample;
      g_aht20_sample_ms = millis();
      char msg[96];
      int32_t t_whole = 0, t_frac = 0, h_whole = 0, h_frac = 0;
      formatAhtValues(g_aht20, t_whole, t_frac, h_whole, h_frac);
      snprintf(msg,
               sizeof(msg),
               "aht20: T=%ld.%02ldC RH=%ld.%02ld%% status=0x%02X",
               static_cast<long>(t_whole),
               static_cast<long>(t_frac),
               static_cast<long>(h_whole),
               static_cast<long>(h_frac),
               g_aht20.status);
      logConsole(msg);
    } else {
      logConsole("aht20: read failed");
    }
    return;
  }

  if (cmd == "AHTRESET") {
    Wire.beginTransmission(AHT20_ADDRESS);
    Wire.write(AHT20_CMD_SOFT_RESET);
    const uint8_t tx_ok = Wire.endTransmission();
    delay(25);
    if (tx_ok != 0) {
      logConsole("aht20: soft reset tx failed");
      return;
    }
    Aht20Sample sample;
    const bool ok = readAht20Now(sample);
    logConsole(ok ? "aht20: reset + probe OK" : "aht20: reset done, read still failing");
    return;
  }

  if (cmd == "SRTEST") {
    runShiftRegisterSelfTest();
    return;
  }

  if (cmd == "D9FLASH") {
    (void)flashD9Led(8, 1000, 1000);
    return;
  }
#endif

  if (cmd == "D9ON" || cmd == "D9OFF") {
#if defined(FIRMWARE_BOARD_F405RG)
    logConsole("d9: automatic communication heartbeat; manual D9ON/D9OFF disabled");
#else
    // D9 is a main-board heartbeat/comms indicator only, not an output-state indicator.
    const bool on = (cmd == "D9ON");
    if (setD9PathEnabled(on)) {
      g_d9_on = on;
    } else {
      logConsole("d9: FAIL indicator write");
    }
#endif
    return;
  }

#if STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  if (cmd == "INTDIAG") {
    const auto regs = fault_diagnostic::readInterruptRegisters(
        [](uint8_t reg, uint8_t& value) {
          return i2cReadReg8(AW95XX_ADDR_ACTIVE, reg, value);
        });
    const bool int_high = digitalRead(PIN_AW9523_INT) == HIGH;
    char msg[96];
    fault_diagnostic::formatInterruptRegisters(msg, sizeof(msg), regs, int_high);
    logConsole(msg);
    return;
  }

  if (cmd == "FAULTDIAG") {
    const bool int_before_high = digitalRead(PIN_AW9523_INT) == HIGH;
    const bool valid = serviceAw9523FaultPath(true);
    const bool int_after_high = digitalRead(PIN_AW9523_INT) == HIGH;
    char msg[128];
    fault_diagnostic::format(msg, sizeof(msg), valid, g_fault_input_snapshot,
                             int_before_high, int_after_high,
                             g_fault_evt_valid, g_fault_evt_active);
    logConsole(msg);
    return;
  }

  if (cmd == "HBON") {
    g_hb_print_enabled = true;
    logConsole("hb: periodic serial output ENABLED");
    return;
  }

  if (cmd == "HBOFF") {
    g_hb_print_enabled = false;
    logConsole("hb: periodic serial output DISABLED");
    return;
  }
#endif

#if STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  if (cmd == "Q3ON") {
    setQ3OnlyEnabled(true);
    return;
  }

  if (cmd == "Q3OFF") {
    setQ3OnlyEnabled(false);
    return;
  }

  if (cmd == "Q1ON") {
    setQ1PathEnabled(true);
    return;
  }

  if (cmd == "Q1OFF") {
    setQ1PathEnabled(false);
    return;
  }

  if (cmd == "Q2ON") {
    setQ2PathEnabled(true);
    return;
  }

  if (cmd == "Q2OFF") {
    setQ2PathEnabled(false);
    return;
  }

  if (cmd == "Q4ON") {
    setQ4PathEnabled(true);
    return;
  }

  if (cmd == "Q4OFF") {
    setQ4PathEnabled(false);
    return;
  }

  if (cmd == "Q5ON") {
    setQ5PathEnabled(true);
    return;
  }

  if (cmd == "Q5OFF") {
    setQ5PathEnabled(false);
    return;
  }

  if (cmd == "Q9ON") {
    setQ9OnlyEnabled(true);
    return;
  }

  if (cmd == "Q9OFF") {
    setQ9OnlyEnabled(false);
    return;
  }

  if (cmd == "Q9DIAG") {
    runQ9ElectricalDiagnostic();
    return;
  }

  if (cmd == "Q39ON") {
    setRangePairEnabled(SR_BIT_3V3_HI, "Q3/Q9", true);
    return;
  }

  if (cmd == "Q39OFF") {
    setRangePairEnabled(SR_BIT_3V3_HI, "Q3/Q9", false);
    return;
  }

  if (cmd == "Q612ON") {
    setRangePairEnabled(SR_BIT_ADJ_LO, "Q2/Q8", true);
    return;
  }

  if (cmd == "Q612OFF") {
    setRangePairEnabled(SR_BIT_ADJ_LO, "Q2/Q8", false);
    return;
  }

  if (cmd == "QSTATE") {
    printRangePairStates();
    return;
  }

  if (cmd == "QSEQ") {
    runRangePairSequence();
    return;
  }

  if (cmd == "INAPROBE") {
    printInaProbeSummary();
    return;
  }

  if (cmd == "INANOW") {
    Ina3221Reading ina_5v = {};
    Ina3221Reading ina_3v3 = {};
    const bool ok_5v = readIna3221(INA3221_ADDR_5V, ina_5v);
    const bool ok_3v3 = readIna3221(INA3221_ADDR_3V3, ina_3v3);
    if (!ok_5v && !ok_3v3) {
      logConsole("ina: no expected devices responded");
      return;
    }
    if (ok_5v) {
      printInaReading(ina_5v, "5V");
    } else {
      logConsole("ina 5V 0x40: read failed");
    }
    if (ok_3v3) {
      printInaReading(ina_3v3, "3V3");
    } else {
      logConsole("ina 3V3 0x41: read failed");
    }
    // Same calibrated HIGH-channel values the telemetry frame publishes.
    const Ina3221Reading* rails[2] = {ok_5v ? &ina_5v : nullptr, ok_3v3 ? &ina_3v3 : nullptr};
    const uint8_t addrs[2] = {INA3221_ADDR_5V, INA3221_ADDR_3V3};
    const char* names[2] = {"5V", "3V3"};
    for (int r = 0; r < 2; ++r) {
      if (rails[r] == nullptr) continue;
      const RailCalibrationConfig& cal = calibrationForRail(addrs[r]);
      char v[16], i[16], msg[80];
      formatVoltageValue(applyVoltageCalibration(rails[r]->channel[0].bus_V, cal), v, sizeof(v));
      formatCurrentValue(applyCurrentCalibration(rails[r]->channel[0].current_mA, cal), i, sizeof(i));
      snprintf(msg, sizeof(msg), "ina cal %s: %sV %smA (telemetry)", names[r], v, i);
      logConsole(msg);
    }
    return;
  }

  if (cmd == "INARAILS") {
    Ina3221Reading ina_5v = {};
    Ina3221Reading ina_3v3 = {};
    const bool ok_5v = readIna3221(INA3221_ADDR_5V, ina_5v);
    const bool ok_3v3 = readIna3221(INA3221_ADDR_3V3, ina_3v3);
    if (!ok_5v && !ok_3v3) {
      logConsole("ina rails: no expected devices responded");
      return;
    }
    printInaRailsSummary(ok_5v ? &ina_5v : nullptr, ok_3v3 ? &ina_3v3 : nullptr);
    return;
  }

  if (cmd == "INADIAG") {
    printInaRawDiagnostics();
    return;
  }
#endif

  if (cmd == "CALSHOW" || cmd == "CFGSHOW") {
    printPersistentConfig();
    return;
  }

  if (cmd.startsWith("CALSET ")) {
    char rail_token[8] = {0};
    float v_gain = 1.0f;
    float v_off_mV = 0.0f;
    float i_gain = 1.0f;
    float i_off_mA = 0.0f;
    if (!parseCalsetCommand(cmd, rail_token, sizeof(rail_token), v_gain, v_off_mV, i_gain, i_off_mA)) {
      logConsole("[CFG] CALSET 5V|3V3 vg vo ig io");
      return;
    }

    if (v_gain <= 0.0f || i_gain <= 0.0f) {
      logConsole("[CFG] CALSET gain<=0");
      return;
    }
    if (v_off_mV < -10000.0f || v_off_mV > 10000.0f || i_off_mA < -50000.0f || i_off_mA > 50000.0f) {
      logConsole("[CFG] CALSET offset range");
      return;
    }

    RailCalibrationConfig* target = nullptr;
    if (strcmp(rail_token, "5V") == 0) {
      target = &g_config.rail_5v;
    } else if (strcmp(rail_token, "3V3") == 0) {
      target = &g_config.rail_3v3;
    } else {
      logConsole("[CFG] CALSET rail 5V|3V3");
      return;
    }

    target->voltage_gain = v_gain;
    target->voltage_offset_mV = v_off_mV;
    target->current_gain = i_gain;
    target->current_offset_mA = i_off_mA;
    savePersistentConfig(false);
    printPersistentConfig();
    return;
  }

  if (cmd == "CFGSAVE") {
    savePersistentConfig(true);
    return;
  }

  if (cmd == "CFGLOAD") {
    (void)loadPersistentConfig(true);
    return;
  }

  if (cmd == "CFGRESET") {
    resetPersistentConfigDefaults();
    savePersistentConfig(true);
    return;
  }

  if (cmd == "CFGERASE") {
    if (erasePersistentConfig(true)) {
      resetPersistentConfigDefaults();
    }
    return;
  }

#if STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  if (cmd == "AWPROBE") {
    printAw95xxProbeSummary();
    return;
  }

  if (cmd == "AWMODE") {
    if (aw95xxEnsureGpioPushPull()) {
      logConsole("aw95xx: forced GPIO + push-pull mode");
    } else {
      logConsole("aw95xx: failed forcing GPIO + push-pull mode");
    }
    aw95xxPrintModeRegs();
    return;
  }

  if (cmd == "AWHB") {
    (void)runAwP10Heartbeat(8, 200, 200);
    return;
  }

  if (cmd == "AWP10ON") {
    uint8_t saved_cfg = 0;
    uint8_t saved_out = 0;
    (void)saved_out;
    if (!aw95xxSetP10OutputMode(saved_cfg, saved_out)) {
      logConsole("aw95xx: failed to set P1.0 output mode");
      return;
    }
    if (aw95xxWriteP10(true)) {
      logConsole("aw95xx: P1.0 forced HIGH");
    } else {
      logConsole("aw95xx: failed to write P1.0 HIGH");
    }
    return;
  }

  if (cmd == "AWP10OFF") {
    uint8_t saved_cfg = 0;
    uint8_t saved_out = 0;
    (void)saved_out;
    if (!aw95xxSetP10OutputMode(saved_cfg, saved_out)) {
      logConsole("aw95xx: failed to set P1.0 output mode");
      return;
    }
    if (aw95xxWriteP10(false)) {
      logConsole("aw95xx: P1.0 forced LOW");
    } else {
      logConsole("aw95xx: failed to write P1.0 LOW");
    }
    return;
  }
#endif

#if !STM32_ENABLE_BRINGUP_BENCH_COMMANDS
  if (isBenchOnlyCommandName(cmd)) {
    char unsupported_msg[96];
    snprintf(unsupported_msg, sizeof(unsupported_msg), "cmd: unsupported in compact profile '%s'", cmd.c_str());
    logConsole(unsupported_msg);
    return;
  }
#endif

  char unknown_msg[80];
  snprintf(unknown_msg, sizeof(unknown_msg), "cmd: unknown '%s'", cmd.c_str());
  logConsole(unknown_msg);
  printCommandHelp();
}

void pollCommands() {
  if (SerialConsole.available()) {
    const String cmd = SerialConsole.readStringUntil('\n');
    handleCommand(cmd);
  }
  pollUdiCommands();
#if defined(FIRMWARE_BOARD_F405RG)
  pollC3Link();
#endif
}

#if defined(FIRMWARE_BOARD_F405RG)
void sendC3Reply(const char* kind, const char* payload) {
  if (kind[0] == 'E') g_c3_err_replies++;
  SerialC3.print(kind);
  SerialC3.println(payload);
}

// Read-only: nothing on this link can change outputs, limits or config.
void handleC3LinkLine(const char* raw) {
  g_c3_rx_lines++;
  String line(raw);
  line.trim();
  if (!line.startsWith("CMD:")) {
    sendC3Reply("ERR:", "FORMAT need CMD:");
    return;
  }
  String rest = line.substring(4);
  rest.trim();
  String cmd = rest;
  cmd.toUpperCase();

#if defined(F405_UART4_LOADER_APP)
  if (cmd == "UPDATE") {
    if (!stopAllOutputs()) {
      sendC3Reply("ERR:", "UPDATE OFF NOT CONFIRMED");
      return;
    }
    sendC3Reply("ACK:", "UPDATE RESET");
    SerialC3.flush();
    NVIC_SystemReset();
    return;
  }
#endif

  if (cmd == "PING") {
    sendC3Reply("ACK:", "PONG");
    return;
  }
  if (cmd == "ECHO" || cmd.startsWith("ECHO ")) {
    String text = rest.substring(4);
    text.trim();
    String payload = text.length() > 0 ? "ECHO " + text : String("ECHO");
    sendC3Reply("ACK:", payload.c_str());
    return;
  }
  if (cmd == "GET CLOCK") {
    const auto status = f405_clock::readStatus();
    sendC3Reply(status.valid ? "ACK:" : "ERR:", status.line);
    return;
  }

  char buf[120];
  if (cmd == "GET STATE") {
    formatStateAck(buf, sizeof(buf));
    sendC3Reply("ACK:", buf);
    return;
  }
  if (cmd == "GET ILIM CH1" || cmd == "GET ILIM CH2") {
    formatIlimAck(buf, sizeof(buf), cmd.endsWith("1") ? 1u : 2u);
    sendC3Reply("ACK:", buf);
    return;
  }

  const auto oc = control_policy::parseOutputCommand(cmd.c_str());
  if (oc.kind == control_policy::OutputCommandKind::Get) {
    formatOutputAck(buf, sizeof(buf));
    sendC3Reply("ACK:", buf);
    return;
  }
  if (oc.kind != control_policy::OutputCommandKind::None || cmd.startsWith("ILIM")) {
    sendC3Reply("ERR:", "READONLY");
    return;
  }
  sendC3Reply("ERR:", "UNKNOWN CMD");
}

// Drains only bytes already received; never waits on the link.
void pollC3Link() {
  while (SerialC3.available() > 0) {
    const auto r = g_c3_line.feed(static_cast<char>(SerialC3.read()));
    if (r == link_line::Result::Line) {
      handleC3LinkLine(g_c3_line.line());
    } else if (r == link_line::Result::Overflow) {
      g_c3_overflows++;
      sendC3Reply("ERR:", "FORMAT line too long");
    }
  }
}
#endif

void pollUdiCommands() {
  while (SerialU3.available() > 0) {
    const char ch = static_cast<char>(SerialU3.read());
    if (ch == '\r') {
      continue;
    }
    if (ch == '\n') {
      if (g_udi_line_len > 0) {
        g_udi_line_buf[g_udi_line_len] = '\0';
        handleUdiCommandLine(String(g_udi_line_buf));
      }
      g_udi_line_len = 0;
      continue;
    }

    if (ch < 0x20 || ch > 0x7E) {
      g_udi_line_len = 0;
      continue;
    }

    if (g_udi_line_len < UDI_MAX_LINE) {
      g_udi_line_buf[g_udi_line_len++] = ch;
    } else {
      g_udi_line_len = 0;
      sendUdiErr("FORMAT line too long");
    }
  }
}

bool readAhtStatus(uint8_t& status) {
  if (Wire.requestFrom(static_cast<int>(AHT20_ADDRESS), 1) != 1) {
    return false;
  }
  status = static_cast<uint8_t>(Wire.read());
  return true;
}

bool initAhtIfNeeded() {
  uint8_t status = 0;
  if (!readAhtStatus(status)) return false;
  if ((status & AHT20_STATUS_CALIBRATED) != 0) return true;

  Wire.beginTransmission(AHT20_ADDRESS);
  Wire.write(AHT20_CMD_INIT);
  Wire.write(0x08);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;
  delay(12);
  if (!readAhtStatus(status)) return false;
  return (status & AHT20_STATUS_CALIBRATED) != 0;
}

bool readAht20Now(Aht20Sample& out) {
  out.valid = false;

  if (!initAhtIfNeeded()) {
    return false;
  }

  Wire.beginTransmission(AHT20_ADDRESS);
  Wire.write(AHT20_CMD_MEASURE);
  Wire.write(0x33);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;

  delay(80);

  uint8_t status = 0;
  const uint32_t deadline = millis() + 120;
  while (millis() < deadline) {
    if (!readAhtStatus(status)) return false;
    if ((status & AHT20_STATUS_BUSY) == 0) break;
    delay(10);
  }
  if ((status & AHT20_STATUS_BUSY) != 0) return false;

  uint8_t frame[7] = {0};
  if (Wire.requestFrom(static_cast<int>(AHT20_ADDRESS), 7) != 7) {
    return false;
  }
  for (size_t i = 0; i < 7; i++) {
    frame[i] = static_cast<uint8_t>(Wire.read());
  }

  const uint32_t raw_h =
      (static_cast<uint32_t>(frame[1]) << 12) |
      (static_cast<uint32_t>(frame[2]) << 4) |
      ((static_cast<uint32_t>(frame[3]) & 0xF0) >> 4);
  const uint32_t raw_t =
      ((static_cast<uint32_t>(frame[3]) & 0x0F) << 16) |
      (static_cast<uint32_t>(frame[4]) << 8) |
      static_cast<uint32_t>(frame[5]);

  out.humidity_pct = (static_cast<float>(raw_h) * 100.0f) / 1048576.0f;
  out.temp_C = (static_cast<float>(raw_t) * 200.0f) / 1048576.0f - 50.0f;
  out.status = frame[0];
  out.valid = true;
  return true;
}

bool hasShiftRegisterLatchPin() {
  return PIN_SR_LATCH >= 0;
}

bool srShiftOut16(uint16_t value) {
  if (!control_policy::srCommitState(PIN_SR_LATCH, value, g_sr_state)) {
    logConsole("sr: no latch pin on this board; write rejected");
    return false;
  }
  const uint8_t sr_latch_pin = static_cast<uint8_t>(PIN_SR_LATCH);
  digitalWrite(sr_latch_pin, LOW);
  SPI.transfer(static_cast<uint8_t>((value >> 8) & 0xFF));
  SPI.transfer(static_cast<uint8_t>(value & 0xFF));
  digitalWrite(sr_latch_pin, HIGH);
  delayMicroseconds(2);
  digitalWrite(sr_latch_pin, LOW);
  return true;
}

static bool flashD9LedSrFallback(uint8_t blinks, uint16_t on_ms, uint16_t off_ms) {
  if (!hasShiftRegisterLatchPin()) {
    logConsole("d9: FAIL aw95xx unavailable and no SR fallback");
    return false;
  }
  logConsole("d9: using SR fallback backend");
  const uint16_t mask = static_cast<uint16_t>((1u << SR_BIT_3V3_HI) | (1u << SR_BIT_3V3_LO));
  const uint16_t saved = g_sr_state;
  // PMOS high-side behavior on this path: gate-low enables, gate-high disables.
  const uint16_t ch2_on = static_cast<uint16_t>(saved & ~mask);
  const uint16_t ch2_off = static_cast<uint16_t>(saved | mask);

  char msg[96];
  snprintf(msg,
           sizeof(msg),
           "d9: flashing %u cycles (on=%u ms off=%u ms)",
           static_cast<unsigned>(blinks),
           static_cast<unsigned>(on_ms),
           static_cast<unsigned>(off_ms));
  logConsole(msg);

  for (uint8_t i = 0; i < blinks; ++i) {
    srShiftOut16(ch2_on);
    delay(on_ms);
    srShiftOut16(ch2_off);
    delay(off_ms);
  }

  srShiftOut16(saved);
  logConsole("d9: flash sequence complete");
  return true;
}

bool flashD9Led(uint8_t blinks, uint16_t on_ms, uint16_t off_ms) {
  AwP10HardwareBackend hw;
  return aw_p10::flashD9(hw, flashD9LedSrFallback, blinks, on_ms, off_ms);
}

bool setD9PathEnabled(bool enabled) {
  // D9 is the AW9523 P1.0 indicator only. The old shift-register fallback drove
  // the F103 CH2 PMOS gates and is intentionally gone.
  if (!i2cPing(AW95XX_ADDR_ACTIVE)) {
    logConsole("d9: aw95xx unavailable");
    return false;
  }
  uint8_t saved_cfg = 0;
  uint8_t saved_out = 0;
  if (!aw95xxSetP10OutputMode(saved_cfg, saved_out)) {
    logConsole("aw95xx: failed to set P1.0 output mode");
    return false;
  }
  if (aw95xxWriteP10(enabled)) {
    logConsole(enabled ? "d9: aw95xx P1.0 forced ON" : "d9: aw95xx P1.0 forced OFF");
    return true;
  }
  logConsole(enabled ? "d9: aw95xx P1.0 ON write failed" : "d9: aw95xx P1.0 OFF write failed");
  return false;
}

// CH1/CH2 range-path bits on the regulator AW9523 P0 (#128). ON drives the high
// path (bench-proven terminal output on Rev-B/C, 2026-10-07) and holds the low
// path off; OFF clears both. P0.0/P0.5 (Q3/Q9 buck ON/OFF) are not touched.
static const uint8_t CH_HIGH_MASK[2] = {AW95XX_P01_MASK, AW95XX_P03_MASK};
static const uint8_t CH_LOW_MASK[2] = {AW95XX_P02_MASK, AW95XX_P04_MASK};

bool setChannelOutput(uint8_t ch, bool on) {
  const uint8_t hi = CH_HIGH_MASK[ch];
  const uint8_t lo = CH_LOW_MASK[ch];
  uint8_t p0_out = 0;
  bool ok = i2cPing(AW95XX_ADDR_ACTIVE) && aw95xxSetP0MaskOutputMode(static_cast<uint8_t>(hi | lo));
  if (ok) {
    if (on) {
      ok = aw95xxWriteP0Mask(lo, false, p0_out) && aw95xxWriteP0Mask(hi, true, p0_out);
    } else {
      ok = aw95xxWriteP0Mask(static_cast<uint8_t>(hi | lo), false, p0_out);
    }
  }
  ok = ok && control_policy::channelBitsMatch(p0_out, hi, lo, on);
  g_channel_state[ch] = control_policy::channelStateAfterWrite(on, ok);
  return ok;
}

bool stopAllOutputs() {
  const bool ok1 = setChannelOutput(0, false);
  const bool ok2 = setChannelOutput(1, false);
  return ok1 && ok2;
}

void markChannelsUnknownForP0Mask(uint8_t mask) {
  for (uint8_t ch = 0; ch < 2; ++ch) {
    if (mask & static_cast<uint8_t>(CH_HIGH_MASK[ch] | CH_LOW_MASK[ch])) {
      g_channel_state[ch] = control_policy::ChannelState::Unknown;
    }
  }
}

// Shared by the CrowPanel link (reply_udi) and the USB/debug console. Returns
// false when cmd is not an output command. An ACK reports the commanded state,
// not a measured rail.
bool handleOutputCommand(const String& cmd, bool reply_udi) {
  using namespace control_policy;
  auto reply = [reply_udi](const char* kind, const char* payload) {
    if (reply_udi) {
      SerialU3.print(kind);
      SerialU3.println(payload);
    }
    char msg[96];
    snprintf(msg, sizeof(msg), "output: %s%s", kind, payload);
    logConsole(msg);
  };

  const OutputCommand oc = parseOutputCommand(cmd.c_str());
  char buf[64];
  switch (oc.kind) {
    case OutputCommandKind::None:
      return false;

    case OutputCommandKind::RejectedLegacyOn:
      reply("ERR:", "OUTPUT ON unsupported; use OUTPUT CH1|CH2 ON");
      return true;

    case OutputCommandKind::Get:
      formatOutputAck(buf, sizeof(buf));
      reply("ACK:", buf);
      return true;

    case OutputCommandKind::StopAll: {
      const bool ok = stopAllOutputs();
      if (!ok) {
        snprintf(buf, sizeof(buf), "STOP ALL write fail CH1=%s CH2=%s",
                 channelStateName(g_channel_state[0]), channelStateName(g_channel_state[1]));
        reply("ERR:", buf);
        return true;
      }
      // The current CrowPanel matches pending OUTPUT commands on an "OUTPUT" ACK.
      reply("ACK:", cmd == "OUTPUT OFF" ? "OUTPUT OFF" : "STOP ALL");
      // Legacy aggregate event understood by current CrowPanel firmware.
      reply("EVT:", "OUTPUT OFF");
      return true;
    }

    case OutputCommandKind::SetChannel: {
      const unsigned ch_num = static_cast<unsigned>(oc.channel) + 1u;
      if (oc.on) {
        const bool fault_ok = serviceAw9523FaultPath(true);
        if (!channelOnAllowed(fault_ok, g_fault_sum_active)) {
          snprintf(buf, sizeof(buf), "OUTPUT CH%u ON refused fault=%s",
                   ch_num, fault_ok ? "TRIP" : "UNREADABLE");
          reply("ERR:", buf);
          return true;
        }
      }
      const bool ok = setChannelOutput(oc.channel, oc.on);
      snprintf(buf, sizeof(buf), "OUTPUT CH%u %s", ch_num, oc.on ? "ON" : "OFF");
      if (!ok) {
        char err[80];
        snprintf(err, sizeof(err), "%s write fail state=UNKNOWN", buf);
        reply("ERR:", err);
        return true;
      }
      reply("ACK:", buf);
      reply("EVT:", buf);
      return true;
    }
  }
  return false;
}

bool setRangePairEnabled(uint8_t bit, const char* label, bool enabled) {
  uint8_t p0_mask = 0;
  const char* p0_desc = "";
  if (bit == SR_BIT_3V3_HI) {
    // From Rev-C netlist provided by operator:
    // Q3 gate path is tied to ISET_MPU_5V (U5 P0.0),
    // Q9 gate path is tied to ISET_MPU_3V3 (U5 P0.5).
    p0_mask = static_cast<uint8_t>(AW95XX_P00_MASK | AW95XX_P05_MASK);
    p0_desc = "P0.0+P0.5";
  } else if (bit == SR_BIT_ADJ_LO) {
    p0_mask = AW95XX_P01_MASK; // P0.1 = ESP- GPIO 5V Hi (Q2/Q8 path, matches setQ2PathEnabled).
                               // NOT a Q6/Q12 path - Q12's gate is driven by the
                               // FAULT_CRITICAL_SUM fault network, not the AW9523.
    p0_desc = "P0.1";
  }

  if (p0_mask != 0) {
    markChannelsUnknownForP0Mask(p0_mask);
  }
  if (p0_mask != 0 && i2cPing(AW95XX_ADDR_ACTIVE)) {
    if (!aw95xxSetP0MaskOutputMode(p0_mask)) {
      logConsole("aw95xx: failed to set P0 pin output mode for range control");
      return false;
    }

    // EN nets are active-high on this Rev-C path.
    uint8_t p0_out_after = 0;
    if (!aw95xxWriteP0Mask(p0_mask, enabled, p0_out_after)) {
      logConsole("aw95xx: failed to write P0 pin for range control");
      return false;
    }

    char msg[128];
    snprintf(msg,
             sizeof(msg),
             "range: %s forced %s via aw95xx %s (p0=0x%02X)",
             label,
             enabled ? "ON" : "OFF",
             p0_desc,
             static_cast<unsigned>(p0_out_after));
    logConsole(msg);
    return true;
  }

  // Fallback for legacy hardware paths that still use the shift-register chain.
  const uint16_t mask = static_cast<uint16_t>(1u << bit);
  const uint16_t on_state = static_cast<uint16_t>(g_sr_state & ~mask);
  const uint16_t off_state = static_cast<uint16_t>(g_sr_state | mask);
  if (!srShiftOut16(enabled ? on_state : off_state)) {
    char fail_msg[80];
    snprintf(fail_msg, sizeof(fail_msg), "range: FAIL %s no aw95xx path and no SR fallback", label);
    logConsole(fail_msg);
    return false;
  }

  char msg[112];
  snprintf(msg,
           sizeof(msg),
           "range: %s forced %s via SR fallback (bit%u=%u, sr=0x%04X)",
           label,
           enabled ? "ON" : "OFF",
           static_cast<unsigned>(bit),
           static_cast<unsigned>((g_sr_state >> bit) & 0x1u),
           static_cast<unsigned>(g_sr_state));
  logConsole(msg);
  return true;
}

bool setQ3OnlyEnabled(bool enabled) {
  if (i2cPing(AW95XX_ADDR_ACTIVE)) {
    if (!aw95xxSetP0MaskOutputMode(AW95XX_P00_MASK)) {
      logConsole("aw95xx: failed to set P0.0 output mode for Q3-only control");
      return false;
    }

    uint8_t p0_out_after = 0;
    if (!aw95xxWriteP0Mask(AW95XX_P00_MASK, enabled, p0_out_after)) {
      logConsole("aw95xx: failed to write P0.0 for Q3-only control");
      return false;
    }

    char msg[120];
    snprintf(msg,
             sizeof(msg),
             "range: Q3-only forced %s via aw95xx P0.0 (p0=0x%02X)",
             enabled ? "ON" : "OFF",
             static_cast<unsigned>(p0_out_after));
    logConsole(msg);
    logAwP0MaskElectricalState("Q3/P0.0", AW95XX_P00_MASK, enabled);
    return true;
  }

  logConsole("range: Q3-only fallback to combined Q3/Q9");
  return setRangePairEnabled(SR_BIT_3V3_HI, "Q3/Q9", enabled);
}

bool setQ9OnlyEnabled(bool enabled) {
  if (i2cPing(AW95XX_ADDR_ACTIVE)) {
    if (!aw95xxSetP0MaskOutputMode(AW95XX_P05_MASK)) {
      logConsole("aw95xx: failed to set P0.5 output mode for Q9-only control");
      return false;
    }

    uint8_t p0_out_after = 0;
    if (!aw95xxWriteP0Mask(AW95XX_P05_MASK, enabled, p0_out_after)) {
      logConsole("aw95xx: failed to write P0.5 for Q9-only control");
      return false;
    }

    char msg[120];
    snprintf(msg,
             sizeof(msg),
             "range: Q9-only forced %s via aw95xx P0.5 (p0=0x%02X)",
             enabled ? "ON" : "OFF",
             static_cast<unsigned>(p0_out_after));
    logConsole(msg);
    logAwP0MaskElectricalState("Q9/P0.5", AW95XX_P05_MASK, enabled);
    return true;
  }

  logConsole("range: Q9-only fallback to combined Q3/Q9");
  return setRangePairEnabled(SR_BIT_3V3_HI, "Q3/Q9", enabled);
}

void setAwP0GatePathEnabled(uint8_t mask, uint8_t pin, const char* label, bool enabled) {
  // Raw bench gate writes bypass the channel contract.
  markChannelsUnknownForP0Mask(mask);
  if (!i2cPing(AW95XX_ADDR_ACTIVE)) {
    logConsole("range: aw95xx unavailable for direct gate-path control");
    return;
  }

  if (!aw95xxSetP0MaskOutputMode(mask)) {
    logConsole("aw95xx: failed to set P0 output mode for direct gate-path control");
    return;
  }

  uint8_t p0_out_after = 0;
  if (!aw95xxWriteP0Mask(mask, enabled, p0_out_after)) {
    logConsole("aw95xx: failed to write P0 output for direct gate-path control");
    return;
  }

  char msg[136];
  snprintf(msg,
           sizeof(msg),
           "range: %s forced %s via aw95xx P0.%u (p0=0x%02X)",
           label,
           enabled ? "ON" : "OFF",
           static_cast<unsigned>(pin),
           static_cast<unsigned>(p0_out_after));
  logConsole(msg);
  logAwP0MaskElectricalState(label, mask, enabled);
}

void setQ1PathEnabled(bool enabled) {
  setAwP0GatePathEnabled(AW95XX_P02_MASK, AW95XX_PIN_P0_2, "Q1/Q7", enabled);
}

void setQ2PathEnabled(bool enabled) {
  setAwP0GatePathEnabled(AW95XX_P01_MASK, AW95XX_PIN_P0_1, "Q2/Q8", enabled);
}

void setQ4PathEnabled(bool enabled) {
  setAwP0GatePathEnabled(AW95XX_P04_MASK, AW95XX_PIN_P0_4, "Q4/Q10", enabled);
}

void setQ5PathEnabled(bool enabled) {
  setAwP0GatePathEnabled(AW95XX_P03_MASK, AW95XX_PIN_P0_3, "Q5/Q11", enabled);
}

void runQ9ElectricalDiagnostic() {
  if (!i2cPing(AW95XX_ADDR_ACTIVE)) {
    logConsole("q9 diag: aw95xx unavailable");
    return;
  }

  if (!aw95xxEnsureGpioPushPull()) {
    logConsole("q9 diag: failed to enforce push-pull mode");
    return;
  }

  logConsole("q9 diag: start (P0.5 low -> high -> input)");

  g_aw.pinMode(AW95XX_PIN_P0_5, OUTPUT);
  g_aw.digitalWrite(AW95XX_PIN_P0_5, LOW);
  delay(5);
  logAwP0MaskElectricalState("Q9/P0.5 LOW", AW95XX_P05_MASK, false);

  g_aw.pinMode(AW95XX_PIN_P0_5, OUTPUT);
  g_aw.digitalWrite(AW95XX_PIN_P0_5, HIGH);
  delay(5);
  logAwP0MaskElectricalState("Q9/P0.5 HIGH", AW95XX_P05_MASK, true);

  g_aw.pinMode(AW95XX_PIN_P0_5, INPUT);
  delay(5);

  uint8_t p0_in = 0;
  uint8_t p0_cfg = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INPUT_P0, p0_in) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, p0_cfg)) {
    logConsole("q9 diag: failed reading input/config after Hi-Z");
  } else {
    const unsigned in_bit = (p0_in & AW95XX_P05_MASK) ? 1u : 0u;
    const unsigned is_input = (p0_cfg & AW95XX_P05_MASK) ? 1u : 0u;
    char msg[144];
    snprintf(msg,
             sizeof(msg),
             "q9 diag: Hi-Z sample in=%u dir=%s (p0_in=0x%02X cfg0=0x%02X)",
             in_bit,
             is_input ? "IN" : "OUT",
             static_cast<unsigned>(p0_in),
             static_cast<unsigned>(p0_cfg));
    logConsole(msg);
  }

  // Restore default board policy after test.
  if (aw95xxEnsureGpioPushPull()) {
    logConsole("q9 diag: end (policy restored)");
  } else {
    logConsole("q9 diag: end (failed restoring policy)");
  }
}

void aw95xxBootInit() {
  if (!i2cPing(AW95XX_ADDR_ACTIVE)) {
    g_aw_boot_state = AW_BOOT_SKIP;
    logConsole("aw95xx boot: 0x58 not detected, skipping init");
    return;
  }

  if (!aw95xxEnsureGpioPushPull()) {
    g_aw_boot_state = AW_BOOT_HOLD;
    logConsole("aw95xx boot: failed to enforce GPIO + push-pull policy");
    return;
  }

  // Default control outputs low at boot for deterministic inactive state.
  uint8_t p0_out_after = 0;
  const uint8_t boot_mask = static_cast<uint8_t>(AW95XX_P00_MASK | AW95XX_P01_MASK | AW95XX_P02_MASK |
                                                 AW95XX_P03_MASK | AW95XX_P04_MASK | AW95XX_P05_MASK);
  if (!aw95xxWriteP0Mask(boot_mask, false, p0_out_after)) {
    g_aw_boot_state = AW_BOOT_HOLD;
    logConsole("aw95xx boot: failed forcing P0.0/P0.1/P0.5 low");
  } else {
    g_aw_boot_state = AW_BOOT_PASS;
    char msg[96];
    snprintf(msg,
             sizeof(msg),
             "aw95xx boot: p0 forced low (0x%02X)",
             static_cast<unsigned>(p0_out_after));
    logConsole(msg);
  }

  // Keep P1.0 low by default as well.
  const bool p1_0_low = aw95xxWriteP10(false);
#if defined(FIRMWARE_BOARD_F405RG)
  regulator_heartbeat::recordWrite(g_d9_heartbeat_state, regulator_heartbeat::Action::SetLow,
                                   p1_0_low, millis());
  g_d9_heartbeat_write_error_logged = !p1_0_low;
  if (!p1_0_low) {
    logConsole("aw95xx boot: D9 heartbeat OFF not confirmed");
  }
#endif

  // Interrupts only on the P0.6/P0.7 fault inputs, none on P1, then read both
  // input ports to clear anything latched since AW power-up/reset.
  const bool int_cfg_ok = aw95xxApplyInterruptConfig();
  char int_msg[96];
  snprintf(int_msg,
           sizeof(int_msg),
           "aw95xx boot: int_en p0=0x%02X p1=0xFF %s INT=%s",
           static_cast<unsigned>(AW95XX_INT_EN_P0_POLICY),
           int_cfg_ok ? "OK" : "FAIL",
           digitalRead(PIN_AW9523_INT) == HIGH ? "HIGH" : "LOW");
  logConsole(int_msg);
  aw95xxPrintModeRegs();
}

// Writes the interrupt-enable policy and acknowledges any latched interrupt by
// reading both input ports.
bool aw95xxApplyInterruptConfig() {
  uint8_t p0_in = 0;
  uint8_t p1_in = 0;
  return i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INT_EN_P0, AW95XX_INT_EN_P0_POLICY) &&
         i2cWriteReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INT_EN_P1, AW95XX_INT_EN_P1_POLICY) &&
         i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INPUT_P0, p0_in) &&
         i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INPUT_P1, p1_in);
}

// An AW reset (e.g. a +3.3V Boot brown-out) restores the all-enabled interrupt
// defaults and default port config, silently dropping any channel that was ON.
// Detect it by reading the enable registers back; then redo AW init and force
// both channels to a confirmed OFF so the reported state stays truthful.
void aw95xxCheckInterruptConfig() {
  uint8_t en_p0 = 0;
  uint8_t en_p1 = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INT_EN_P0, en_p0) ||
      !i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INT_EN_P1, en_p1)) {
    return;
  }
  if (en_p0 == AW95XX_INT_EN_P0_POLICY && en_p1 == AW95XX_INT_EN_P1_POLICY) {
    return;
  }
  char msg[112];
  snprintf(msg,
           sizeof(msg),
           "aw95xx: reset detected (int_en p0=0x%02X p1=0x%02X); re-init, outputs OFF",
           static_cast<unsigned>(en_p0),
           static_cast<unsigned>(en_p1));
  logConsole(msg);
  g_channel_state[0] = control_policy::ChannelState::Unknown;
  g_channel_state[1] = control_policy::ChannelState::Unknown;
  g_d9_on = false;
  aw95xxBootInit();
  if (stopAllOutputs()) {
    sendUdiEvt("OUTPUT OFF");
  } else {
    logConsole("aw95xx: post-reset OFF not confirmed; state UNKNOWN");
  }
}

const char* awBootStateString() {
  switch (g_aw_boot_state) {
    case AW_BOOT_SKIP:
      return "SKIP";
    case AW_BOOT_PASS:
      return "PASS";
    case AW_BOOT_HOLD:
      return "HOLD";
    case AW_BOOT_UNKNOWN:
    default:
      return "UNK";
  }
}

void printRangePairStates() {
  uint8_t p0_cfg = 0;
  uint8_t p0_out = 0;
  if (i2cPing(AW95XX_ADDR_ACTIVE) &&
      i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_CONFIG_P0, p0_cfg) &&
      i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_OUTPUT_P0, p0_out)) {
    const unsigned q39_q3 = static_cast<unsigned>((p0_out & AW95XX_P00_MASK) != 0);
    const unsigned q2_q8 = static_cast<unsigned>((p0_out & AW95XX_P01_MASK) != 0);
    const unsigned q1_q7 = static_cast<unsigned>((p0_out & AW95XX_P02_MASK) != 0);
    const unsigned q5_q11 = static_cast<unsigned>((p0_out & AW95XX_P03_MASK) != 0);
    const unsigned q4_q10 = static_cast<unsigned>((p0_out & AW95XX_P04_MASK) != 0);
    const unsigned q39_q9 = static_cast<unsigned>((p0_out & AW95XX_P05_MASK) != 0);
    char msg[320];
    snprintf(msg,
             sizeof(msg),
             "range: p0=0x%02X c0=0x%02X Q1=%u Q2=%u Q3=%u Q4=%u Q5=%u Q9=%u",
             static_cast<unsigned>(p0_out),
             static_cast<unsigned>(p0_cfg),
             q1_q7,
             q2_q8,
             q39_q3,
             q4_q10,
             q5_q11,
             q39_q9);
    logConsole(msg);
    return;
  }

  if (!hasShiftRegisterLatchPin()) {
    logConsole("range: FAIL aw95xx P0 readback unavailable and no SR on this board");
    return;
  }

  char msg[120];
  const unsigned q39_bit = static_cast<unsigned>((g_sr_state >> SR_BIT_3V3_HI) & 0x1u);
  const unsigned q28_bit = static_cast<unsigned>((g_sr_state >> SR_BIT_ADJ_LO) & 0x1u);
  snprintf(msg,
           sizeof(msg),
           "range: SR fallback sr=0x%04X Q39(b%u)=%u Q28(b%u)=%u",
           static_cast<unsigned>(g_sr_state),
           static_cast<unsigned>(SR_BIT_3V3_HI),
           q39_bit,
           static_cast<unsigned>(SR_BIT_ADJ_LO),
           q28_bit);
  logConsole(msg);
}

void captureRangeSequenceSnapshot(const char* step) {
  char tag[64];
  snprintf(tag, sizeof(tag), "range seq: %s", step);
  logConsole(tag);
  printRangePairStates();

  Ina3221Reading ina_5v = {};
  Ina3221Reading ina_3v3 = {};
  const bool ok_5v = readIna3221(INA3221_ADDR_5V, ina_5v);
  const bool ok_3v3 = readIna3221(INA3221_ADDR_3V3, ina_3v3);
  if (!ok_5v && !ok_3v3) {
    logConsole("ina rails: no expected devices responded");
    return;
  }
  printInaRailsSummary(ok_5v ? &ina_5v : nullptr, ok_3v3 ? &ina_3v3 : nullptr);
}

void runRangePairSequence() {
  struct Step {
    uint8_t bit;
    const char* label;
    bool enabled;
    const char* snapshot;
  };
  static const Step steps[] = {
      {SR_BIT_3V3_HI, "Q3/Q9", false, "S1 Q39OFF"},
      {SR_BIT_3V3_HI, "Q3/Q9", true, "S2 Q39ON"},
      {SR_BIT_3V3_HI, "Q3/Q9", false, "S3 Q39OFF"},
      {SR_BIT_ADJ_LO, "Q2/Q8", false, "S4 Q612OFF"},
      {SR_BIT_ADJ_LO, "Q2/Q8", true, "S5 Q612ON"},
      {SR_BIT_ADJ_LO, "Q2/Q8", false, "S6 Q612OFF"},
  };

  logConsole("range seq: begin (Q3/Q9 then Q2/Q8)");
  captureRangeSequenceSnapshot("B0 baseline");

  for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++) {
    if (!setRangePairEnabled(steps[i].bit, steps[i].label, steps[i].enabled)) {
      logConsole("range seq: ABORT control path unavailable");
      return;
    }
    delay(40);
    captureRangeSequenceSnapshot(steps[i].snapshot);
  }

  logConsole("range seq: complete");
}

void runShiftRegisterSelfTest() {
  static const uint16_t patterns[] = {
      0x0000,
      0xFFFF,
      0xAAAA,
      0x5555,
      0x00F0,
      0x0F00,
  };

  if (!hasShiftRegisterLatchPin()) {
    logConsole("sr: FAIL no shift-register latch pin on this board");
    return;
  }
  logConsole("sr: self-test begin (interface only)");
  for (size_t i = 0; i < sizeof(patterns) / sizeof(patterns[0]); i++) {
    srShiftOut16(patterns[i]);
    char msg[64];
    snprintf(msg,
             sizeof(msg),
             "sr: pattern[%lu]=0x%04X",
             static_cast<unsigned long>(i),
             static_cast<unsigned>(patterns[i]));
    logConsole(msg);
    delay(40);
  }
  srShiftOut16(0x0000);
  logConsole("sr: self-test end");
}

void logHealthSummary() {
  char msg[160];
  // Expired T/RH is reported as STALE, never printed as a current measurement.
  const telemetry_encode::AhtHealth aht =
      telemetry_encode::ahtHealth(g_aht20.valid, g_aht20_sample_ms, millis());
  const bool aht_fresh = aht == telemetry_encode::AhtHealth::Fresh;
  const char* aht_label = telemetry_encode::ahtHealthLabel(aht);
  if (aht_fresh && g_incoming_rail.valid) {
    int32_t t_whole = 0, t_frac = 0, h_whole = 0, h_frac = 0;
    char vin[16], iin[16];
    formatAhtValues(g_aht20, t_whole, t_frac, h_whole, h_frac);
    formatVoltageValue(g_incoming_rail.bus_V, vin, sizeof(vin));
    formatCurrentValue(g_incoming_rail.current_mA, iin, sizeof(iin));
    snprintf(msg,
             sizeof(msg),
             "st f=%s aw=%s aht=%s Vin=%s Iin=%s T=%ld.%02ld RH=%ld.%02ld n=%lu",
             flash_test_passed ? "PASS" : "HOLD",
             awBootStateString(),
             "PASS",
             vin,
             iin,
             static_cast<long>(t_whole),
             static_cast<long>(t_frac),
             static_cast<long>(h_whole),
             static_cast<long>(h_frac),
             static_cast<unsigned long>(flash_test_runs));
  } else if (aht_fresh) {
    int32_t t_whole = 0, t_frac = 0, h_whole = 0, h_frac = 0;
    formatAhtValues(g_aht20, t_whole, t_frac, h_whole, h_frac);
    snprintf(msg,
             sizeof(msg),
             "st f=%s aw=%s aht=%s T=%ld.%02ld RH=%ld.%02ld n=%lu",
             flash_test_passed ? "PASS" : "HOLD",
             awBootStateString(),
             "PASS",
             static_cast<long>(t_whole),
             static_cast<long>(t_frac),
             static_cast<long>(h_whole),
             static_cast<long>(h_frac),
             static_cast<unsigned long>(flash_test_runs));
  } else if (g_incoming_rail.valid) {
    char vin[16], iin[16];
    formatVoltageValue(g_incoming_rail.bus_V, vin, sizeof(vin));
    formatCurrentValue(g_incoming_rail.current_mA, iin, sizeof(iin));
    snprintf(msg,
             sizeof(msg),
             "st f=%s aw=%s aht=%s Vin=%s Iin=%s n=%lu",
             flash_test_passed ? "PASS" : "HOLD",
             awBootStateString(),
             aht_label,
             vin,
             iin,
             static_cast<unsigned long>(flash_test_runs));
  } else {
    snprintf(msg,
             sizeof(msg),
             "st f=%s aw=%s aht=%s n=%lu",
             flash_test_passed ? "PASS" : "HOLD",
             awBootStateString(),
             aht_label,
             static_cast<unsigned long>(flash_test_runs));
  }
  logConsole(msg);
}

void flashSelect() {
  digitalWrite(PIN_FLASH_CS, LOW);
}

void flashDeselect() {
  digitalWrite(PIN_FLASH_CS, HIGH);
}

void flashWriteEnable() {
  flashSelect();
  SPI.transfer(CMD_WREN);
  flashDeselect();
}

uint8_t flashReadStatus1() {
  flashSelect();
  SPI.transfer(CMD_RDSR1);
  const uint8_t sr1 = SPI.transfer(0x00);
  flashDeselect();
  return sr1;
}

bool flashWaitReady(uint32_t timeout_ms) {
  const uint32_t start = millis();
  while ((millis() - start) < timeout_ms) {
    if ((flashReadStatus1() & 0x01) == 0) {
      return true;
    }
    delay(2);
  }
  return false;
}

void flashReadJedec(uint8_t& manufacturer, uint8_t& mem_type, uint8_t& capacity) {
  flashSelect();
  SPI.transfer(CMD_RDID);
  manufacturer = SPI.transfer(0x00);
  mem_type = SPI.transfer(0x00);
  capacity = SPI.transfer(0x00);
  flashDeselect();
}

void flashSectorErase4K(uint32_t address) {
  flashWriteEnable();
  flashSelect();
  SPI.transfer(CMD_SECTOR_ERASE_4K);
  SPI.transfer(static_cast<uint8_t>((address >> 16) & 0xFF));
  SPI.transfer(static_cast<uint8_t>((address >> 8) & 0xFF));
  SPI.transfer(static_cast<uint8_t>(address & 0xFF));
  flashDeselect();
}

void flashPageProgram(uint32_t address, const uint8_t* data, size_t len) {
  flashWriteEnable();
  flashSelect();
  SPI.transfer(CMD_PAGE_PROGRAM);
  SPI.transfer(static_cast<uint8_t>((address >> 16) & 0xFF));
  SPI.transfer(static_cast<uint8_t>((address >> 8) & 0xFF));
  SPI.transfer(static_cast<uint8_t>(address & 0xFF));
  for (size_t i = 0; i < len; i++) {
    SPI.transfer(data[i]);
  }
  flashDeselect();
}

void flashReadData(uint32_t address, uint8_t* data, size_t len) {
  flashSelect();
  SPI.transfer(CMD_READ_DATA);
  SPI.transfer(static_cast<uint8_t>((address >> 16) & 0xFF));
  SPI.transfer(static_cast<uint8_t>((address >> 8) & 0xFF));
  SPI.transfer(static_cast<uint8_t>(address & 0xFF));
  for (size_t i = 0; i < len; i++) {
    data[i] = SPI.transfer(0x00);
  }
  flashDeselect();
}

bool flashWriteData(uint32_t address, const uint8_t* data, size_t len) {
  size_t offset = 0;
  while (offset < len) {
    const uint32_t page_offset = (address + static_cast<uint32_t>(offset)) % W25Q_PAGE_SIZE;
    size_t chunk = static_cast<size_t>(W25Q_PAGE_SIZE - page_offset);
    if (chunk > (len - offset)) {
      chunk = len - offset;
    }

    flashPageProgram(address + static_cast<uint32_t>(offset), data + offset, chunk);
    if (!flashWaitReady(1000)) {
      return false;
    }
    offset += chunk;
  }
  return true;
}

void resetPersistentConfigDefaults() {
  g_config.d9_path_enabled = 0;
  g_config.reserved0 = 0;
  g_config.reserved1 = 0;
  g_config.reserved2 = 0;

  g_config.rail_5v.voltage_gain = 1.0f;
  g_config.rail_5v.voltage_offset_mV = 0.0f;
  g_config.rail_5v.current_gain = 1.0f;
  g_config.rail_5v.current_offset_mA = 0.0f;

  g_config.rail_3v3.voltage_gain = 1.0f;
  g_config.rail_3v3.voltage_offset_mV = 0.0f;
  g_config.rail_3v3.current_gain = 1.0f;
  g_config.rail_3v3.current_offset_mA = 0.0f;
}

bool savePersistentConfig(bool verbose) {
  if (!flash_test_passed) {
    if (verbose) {
      logConsole("[CFG] save skip: flash bad");
    }
    return false;
  }

  PersistentConfigRecord record = {};
  record.magic = FLASH_CFG_MAGIC;
  record.version = FLASH_CFG_VERSION;
  record.payload_len = static_cast<uint16_t>(sizeof(record.payload));
  record.payload = g_config;
  record.crc32 = crc32(reinterpret_cast<const uint8_t*>(&record.payload), sizeof(record.payload));

  flashSectorErase4K(FLASH_CFG_ADDR);
  if (!flashWaitReady(4000)) {
    if (verbose) {
      logConsole("[CFG] save fail: erase tmo");
    }
    return false;
  }

  if (!flashWriteData(FLASH_CFG_ADDR, reinterpret_cast<const uint8_t*>(&record), sizeof(record))) {
    if (verbose) {
      logConsole("[CFG] save fail: write tmo");
    }
    return false;
  }

  if (verbose) {
    logConsole("[CFG] Saved");
  }
  return true;
}

char configRecoveryReasonCode(ConfigRecoveryReason reason) {
  switch (reason) {
    case CFGREC_OK:
      return 'O';
    case CFGREC_FLASH:
      return 'F';
    case CFGREC_NOSIG:
      return 'N';
    case CFGREC_VER:
      return 'V';
    case CFGREC_LEN:
      return 'L';
    case CFGREC_CRC:
      return 'C';
    case CFGREC_GAIN:
      return 'G';
    case CFGREC_UNKNOWN:
    default:
      return 'U';
  }
}

bool loadPersistentConfig(bool verbose) {
  if (!flash_test_passed) {
    g_cfg_recovery_reason = CFGREC_FLASH;
    if (verbose) {
      logConsole("[CFG] load skip: flash bad");
    }
    return false;
  }

  PersistentConfigRecord record = {};
  flashReadData(FLASH_CFG_ADDR, reinterpret_cast<uint8_t*>(&record), sizeof(record));

  if (record.magic != FLASH_CFG_MAGIC) {
    g_cfg_recovery_reason = CFGREC_NOSIG;
    if (verbose) {
      logConsole("[CFG] no signature");
    }
    return false;
  }
  if (record.version != FLASH_CFG_VERSION) {
    g_cfg_recovery_reason = CFGREC_VER;
    if (verbose) {
      char msg[96];
      snprintf(msg,
               sizeof(msg),
               "[CFG] ver %u != %u",
               static_cast<unsigned>(record.version),
               static_cast<unsigned>(FLASH_CFG_VERSION));
      logConsole(msg);
    }
    return false;
  }
  if (record.payload_len != sizeof(record.payload)) {
    g_cfg_recovery_reason = CFGREC_LEN;
    if (verbose) {
      logConsole("[CFG] len mismatch");
    }
    return false;
  }

  const uint32_t expected_crc = crc32(reinterpret_cast<const uint8_t*>(&record.payload), sizeof(record.payload));
  if (record.crc32 != expected_crc) {
    g_cfg_recovery_reason = CFGREC_CRC;
    if (verbose) {
      logConsole("[CFG] crc mismatch");
    }
    return false;
  }

  if (record.payload.rail_5v.voltage_gain <= 0.0f || record.payload.rail_3v3.voltage_gain <= 0.0f ||
      record.payload.rail_5v.current_gain <= 0.0f || record.payload.rail_3v3.current_gain <= 0.0f) {
    g_cfg_recovery_reason = CFGREC_GAIN;
    if (verbose) {
      logConsole("[CFG] gain invalid");
    }
    return false;
  }

  g_config = record.payload;
  g_cfg_recovery_reason = CFGREC_OK;
  if (verbose) {
    logConsole("[CFG] Loaded");
  }
  return true;
}

void initPersistentConfigAtBoot() {
  resetPersistentConfigDefaults();
  g_cfg_recovery_reason = CFGREC_UNKNOWN;
  g_cfg_recovery_defaults = false;
  g_cfg_recovery_saved = false;

  if (!flash_test_passed) {
    g_cfg_recovery_reason = CFGREC_FLASH;
    logConsole("[CFG] flash bad; defaults");
  } else if (!loadPersistentConfig(true)) {
    g_cfg_recovery_defaults = true;
    g_cfg_recovery_saved = savePersistentConfig(true);
  }

  char msg[56];
  snprintf(msg,
           sizeof(msg),
           "[CFG] REC r=%c d=%u s=%u",
           configRecoveryReasonCode(g_cfg_recovery_reason),
           g_cfg_recovery_defaults ? 1u : 0u,
           g_cfg_recovery_saved ? 1u : 0u);
  logConsole(msg);
}

bool erasePersistentConfig(bool verbose) {
  if (!flash_test_passed) {
    if (verbose) {
      logConsole("[CFG] erase skip: flash bad");
    }
    return false;
  }
  flashSectorErase4K(FLASH_CFG_ADDR);
  if (!flashWaitReady(4000)) {
    if (verbose) {
      logConsole("[CFG] erase tmo");
    }
    return false;
  }
  if (verbose) {
    logConsole("[CFG] Erased");
  }
  return true;
}

void printPersistentConfig() {
  char msg[128];
  char vg[20], vo[20], ig[20], io[20];

  snprintf(msg, sizeof(msg), "cfg d9=%s (legacy field, unused)", g_config.d9_path_enabled ? "ON" : "OFF");
  logConsole(msg);

  formatFixedValue(g_config.rail_5v.voltage_gain, 100000, 5, vg, sizeof(vg));
  formatFixedValue(g_config.rail_5v.voltage_offset_mV, 100, 2, vo, sizeof(vo));
  formatFixedValue(g_config.rail_5v.current_gain, 100000, 5, ig, sizeof(ig));
  formatFixedValue(g_config.rail_5v.current_offset_mA, 100, 2, io, sizeof(io));
  snprintf(msg, sizeof(msg), "cal 5V vg=%s voff_mV=%s ig=%s ioff_mA=%s", vg, vo, ig, io);
  logConsole(msg);

  formatFixedValue(g_config.rail_3v3.voltage_gain, 100000, 5, vg, sizeof(vg));
  formatFixedValue(g_config.rail_3v3.voltage_offset_mV, 100, 2, vo, sizeof(vo));
  formatFixedValue(g_config.rail_3v3.current_gain, 100000, 5, ig, sizeof(ig));
  formatFixedValue(g_config.rail_3v3.current_offset_mA, 100, 2, io, sizeof(io));
  snprintf(msg, sizeof(msg), "cal 3V3 vg=%s voff_mV=%s ig=%s ioff_mA=%s", vg, vo, ig, io);
  logConsole(msg);
}

bool runFlashBringupTest() {
  logConsole("flash: begin bring-up test");

  uint8_t manufacturer = 0;
  uint8_t mem_type = 0;
  uint8_t capacity = 0;
  flashReadJedec(manufacturer, mem_type, capacity);

  char id_msg[96];
  snprintf(id_msg,
           sizeof(id_msg),
           "flash: JEDEC ID mfg=0x%02X type=0x%02X cap=0x%02X",
           manufacturer,
           mem_type,
           capacity);
  logConsole(id_msg);

  // Winbond W25Q128 typical ID: EF 40 18.
  if (manufacturer != 0xEF) {
    logConsole("flash: unexpected manufacturer (expected Winbond 0xEF)");
    return false;
  }

  const uint8_t sr1_before = flashReadStatus1();
  char sr_msg[64];
  snprintf(sr_msg, sizeof(sr_msg), "flash: SR1 before=0x%02X", sr1_before);
  logConsole(sr_msg);

  uint8_t tx[FLASH_TEST_LEN];
  uint8_t rx[FLASH_TEST_LEN];
  for (size_t i = 0; i < FLASH_TEST_LEN; i++) {
    tx[i] = static_cast<uint8_t>(0xA0 + i);
    rx[i] = 0;
  }

  flashSectorErase4K(FLASH_TEST_ADDR);
  if (!flashWaitReady(4000)) {
    logConsole("flash: sector erase timeout");
    return false;
  }

  flashPageProgram(FLASH_TEST_ADDR, tx, FLASH_TEST_LEN);
  if (!flashWaitReady(1000)) {
    logConsole("flash: page program timeout");
    return false;
  }

  flashReadData(FLASH_TEST_ADDR, rx, FLASH_TEST_LEN);
  if (memcmp(tx, rx, FLASH_TEST_LEN) != 0) {
    logConsole("flash: readback mismatch");
    return false;
  }

  logConsole("flash: erase/program/readback PASS");
  return true;
}

// ── CRC8 calculation (poly=0x07, init=0x00) ───────────────────────────────
uint8_t crc8(const uint8_t* data, size_t len) {
  uint8_t crc = 0x00;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int j = 0; j < 8; j++) {
      if (crc & 0x80) {
        crc = (crc << 1) ^ 0x07;
      } else {
        crc <<= 1;
      }
    }
  }
  return crc;
}

// ── Build and send an extended telemetry frame on USART3 ──────────────────
// Layout after tag:
// [seq][v5_mV(2)][i5_mA(2)][v3v3_mV(2)][i3v3_mA(2)][temp_C][status][protection_flags]
void publishTelemetry(uint16_t v5_mV,
                      int16_t i5_mA,
                      uint16_t v3v3_mV,
                      int16_t i3v3_mA,
                      uint8_t temp_C,
                      uint8_t status,
                      uint8_t protection_flags) {
  uint8_t frame[FRAME_SIZE];
  frame[0] = FRAME_SOF1;
  frame[1] = FRAME_SOF2;
  frame[2] = FRAME_LEN;
  frame[3] = FRAME_TAG;
  frame[4] = frame_seq++;

  frame[5] = static_cast<uint8_t>(v5_mV & 0xFF);
  frame[6] = static_cast<uint8_t>((v5_mV >> 8) & 0xFF);

  const uint16_t i5_u = static_cast<uint16_t>(i5_mA);
  frame[7] = static_cast<uint8_t>(i5_u & 0xFF);
  frame[8] = static_cast<uint8_t>((i5_u >> 8) & 0xFF);

  frame[9] = static_cast<uint8_t>(v3v3_mV & 0xFF);
  frame[10] = static_cast<uint8_t>((v3v3_mV >> 8) & 0xFF);

  const uint16_t i3_u = static_cast<uint16_t>(i3v3_mA);
  frame[11] = static_cast<uint8_t>(i3_u & 0xFF);
  frame[12] = static_cast<uint8_t>((i3_u >> 8) & 0xFF);

  frame[13] = temp_C;
  frame[14] = status;
  frame[15] = protection_flags;

  // CRC over [2..15] (len + tag + payload)
  frame[16] = crc8(&frame[2], 14);
  
  // Send binary frame
  SerialU3.write(frame, FRAME_SIZE);
}

bool sampleFaultSumFromAw9523() {
  if (!i2cPing(AW95XX_ADDR_ACTIVE)) {
    return false;
  }

  uint8_t p0_in = 0;
  if (!i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INPUT_P0, p0_in)) {
    return false;
  }
  // P1 interrupts are only acknowledged by reading P1; do it so a latched P1
  // interrupt cannot hold INT low, and restore the enable policy if an AW
  // reset re-enabled every interrupt.
  uint8_t p1_in = 0;
  (void)i2cReadReg8(AW95XX_ADDR_ACTIVE, AW95XX_REG_INPUT_P1, p1_in);
  aw95xxCheckInterruptConfig();

  g_fault_input_snapshot = static_cast<uint8_t>(p0_in & AW95XX_FAULT_SUM_INPUT_MASK);
  g_fault_sum_active = control_policy::activeLowFaultSumActive(
      g_fault_input_snapshot, AW95XX_FAULT_SUM_INPUT_MASK);
  g_fault_sum_valid = true;
  g_fault_sum_sample_ms = millis();
  return true;
}

bool serviceAw9523FaultPath(bool force) {
  if (!force && !g_aw_int_pending && digitalRead(PIN_AW9523_INT) == HIGH) {
    return false;
  }

  g_aw_int_pending = false;
  if (!sampleFaultSumFromAw9523()) {
    g_fault_sum_valid = false;
    return false;
  }

  if (!g_fault_evt_valid || (g_fault_evt_active != g_fault_sum_active)) {
    sendUdiEvt(g_fault_sum_active ? "FAULT TRIP" : "FAULT CLEAR");
    g_fault_evt_valid = true;
    g_fault_evt_active = g_fault_sum_active;
  }
  return true;
}

bool isFaultCriticalActive() {
  if (PIN_FAULT_CRITICAL_SUM >= 0) {
    // Legacy direct-GPIO path; not expected on current Rev-C.
    return digitalRead(static_cast<uint8_t>(PIN_FAULT_CRITICAL_SUM)) == LOW;
  }
  return g_fault_sum_valid && g_fault_sum_active;
}

void setup() {
#if defined(FIRMWARE_BOARD_F405RG)
  paintMainStack();
#endif
  // Keep control outputs inactive as early as possible.
  if (PIN_ISET_5V >= 0) {
    pinMode(static_cast<uint8_t>(PIN_ISET_5V), OUTPUT);
    digitalWrite(static_cast<uint8_t>(PIN_ISET_5V), LOW);
  }
  if (PIN_ISET_3V3 >= 0) {
    pinMode(static_cast<uint8_t>(PIN_ISET_3V3), OUTPUT);
    digitalWrite(static_cast<uint8_t>(PIN_ISET_3V3), LOW);
  }
  if (PIN_ISET_CH3 >= 0) {
    pinMode(static_cast<uint8_t>(PIN_ISET_CH3), OUTPUT);
    digitalWrite(static_cast<uint8_t>(PIN_ISET_CH3), LOW);
  }
  if (PIN_FAULT_CRITICAL_SUM >= 0) {
    pinMode(static_cast<uint8_t>(PIN_FAULT_CRITICAL_SUM), INPUT_PULLUP);
  }
  pinMode(PIN_AW9523_INT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_AW9523_INT), onAw9523Interrupt, FALLING);
#if defined(FIRMWARE_BOARD_F405RG)
  g_output_pixels.begin();
  g_output_pixels.setBrightness(OUTPUT_PIXEL_BRIGHTNESS);
  g_output_pixels_ready = true;
  updateOutputPixels();
#endif
  if (HAS_HEARTBEAT_LED) {
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, HEARTBEAT_LED_ACTIVE_LOW ? HIGH : LOW);
  }

  pinMode(PIN_FLASH_CS, OUTPUT);
  digitalWrite(PIN_FLASH_CS, HIGH);

  if (hasShiftRegisterLatchPin()) {
    const uint8_t sr_latch_pin = static_cast<uint8_t>(PIN_SR_LATCH);
    pinMode(sr_latch_pin, OUTPUT);
    digitalWrite(sr_latch_pin, LOW);
  }

  SPI.begin();
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));

  Wire.setSCL(I2C_SCL_PIN);
  Wire.setSDA(I2C_SDA_PIN);
  Wire.begin();

#if !defined(FIRMWARE_BOARD_F405RG)
  SerialConsole.setRx(PIN_DEBUG_RX);
  SerialConsole.setTx(PIN_DEBUG_TX);
#endif
  SerialConsole.begin(115200);
  delay(150);
  logConsole("stm32-bluepill bringup: boot");
#if defined(FIRMWARE_BOARD_F405RG)
  logConsole(f405_clock::readStatus().line);
  logConsole("fault path: configured AW9523 INT");
#else
  logConsole("fault path: AW9523 INT PB7");
#endif

  aw95xxBootInit();
  g_aw_int_pending = true;
  serviceAw9523FaultPath();
#if defined(FIRMWARE_BOARD_F405RG)
  updateOutputPixels();
#endif

  // USART3 on PB10/PB11 for future HAT->CrowPanel link validation.
  SerialU3.begin(115200);
  SerialU3.println("stm32-bluepill usart3: ready");
  logConsole("stm32-bluepill usart3: ready");
#if defined(FIRMWARE_BOARD_F405RG)
  SerialC3.begin(115200);
#endif

  printCommandHelp();
  flash_test_passed = runFlashBringupTest();
  flash_test_runs = 1;
  initPersistentConfigAtBoot();
  // Outputs always boot OFF; aw95xxBootInit() already drove every P0 control bit
  // and the D9 indicator low. Re-assert and confirm by readback.
  if (hasShiftRegisterLatchPin()) {
    // F103 SR boards: CH2 PMOS gates are active-low, so drive them high (off).
    const uint16_t sr_3v3_mask = static_cast<uint16_t>((1u << SR_BIT_3V3_HI) | (1u << SR_BIT_3V3_LO));
    if (!srShiftOut16(static_cast<uint16_t>(g_sr_state | sr_3v3_mask))) {
      logConsole("output: boot SR 3V3 gates OFF write failed");
    }
  }
  if (stopAllOutputs()) {
    logConsole("output: boot CH1=OFF CH2=OFF");
  } else {
    logConsole("output: boot OFF not confirmed; state UNKNOWN");
  }
#if defined(FIRMWARE_BOARD_F405RG)
  updateOutputPixels();
#endif
  printPersistentConfig();

  Aht20Sample boot_sample;
  if (readAht20Now(boot_sample)) {
    g_aht20 = boot_sample;
    g_aht20_sample_ms = millis();
    logConsole("aht20: startup probe PASS");
  } else {
    logConsole("aht20: startup probe HOLD");
  }
  printInaProbeSummary();
  if (refreshIncomingRailSample()) {
    logConsole("ina: incoming rail sample PASS");
  } else {
    logConsole("ina: incoming rail sample HOLD");
  }
  logHealthSummary();
#if defined(FIRMWARE_BOARD_F405RG)
  g_boot_log_capturing = false;
#endif
}

void loop() {
#if defined(FIRMWARE_BOARD_F405RG)
  const uint32_t loop_start_us = micros();
#endif
  pollCommands();
  serviceAw9523FaultPath();

  static uint32_t lastAwIntCheckMs = 0;
  bool regulator_communication_succeeded = false;
  if (millis() - lastAwIntCheckMs >= FAULT_SAMPLE_REFRESH_MS) {
    lastAwIntCheckMs = millis();
#if defined(FIRMWARE_BOARD_F405RG)
    regulator_communication_succeeded = serviceAw9523FaultPath(true);
#else
    aw95xxCheckInterruptConfig();
#endif
  }
#if defined(FIRMWARE_BOARD_F405RG)
  updateD9Heartbeat(regulator_communication_succeeded);
  updateOutputPixels();
#endif

  static uint32_t lastMs = 0;
  static uint32_t lastSummaryMs = 0;
  uint32_t now = millis();

  if (now - lastMs >= 5000) {
    lastMs = now;
    if (HAS_HEARTBEAT_LED) {
      digitalWrite(PIN_STATUS_LED, HEARTBEAT_LED_ACTIVE_LOW ? LOW : HIGH);
      delay(40);
      digitalWrite(PIN_STATUS_LED, HEARTBEAT_LED_ACTIVE_LOW ? HIGH : LOW);
    }

    refreshIncomingRailSample();

    if (g_hb_print_enabled) {
      logConsole("hb");

      if (g_incoming_rail.valid) {
        char ina_hb_msg[96];
        char vin[16], iin[16];
        formatVoltageValue(g_incoming_rail.bus_V, vin, sizeof(vin));
        formatCurrentValue(g_incoming_rail.current_mA, iin, sizeof(iin));
        snprintf(ina_hb_msg,
                 sizeof(ina_hb_msg),
                 "ina hb: Vin=%sV Iin=%smA",
                 vin,
                 iin);
        logConsole(ina_hb_msg);
      } else {
        logConsole("ina hb: HOLD");
      }

      if (!flash_test_passed) {
        logConsole("flash: HOLD (bring-up test failed)");
      }
    }
  }

  static uint32_t lastTelemetryMs = 0;
  if (now - lastTelemetryMs >= TELEMETRY_PERIOD_MS) {
    lastTelemetryMs = now;

    // Publish live telemetry from INA3221 rails. Missing readings are sent as the
    // telemetry_encode sentinels; no substitute values are published.
    Ina3221Reading ina_5v = {};
    Ina3221Reading ina_3v3 = {};
    const bool ok_5v = readIna3221(INA3221_ADDR_5V, ina_5v);
    const bool ok_3v3 = readIna3221(INA3221_ADDR_3V3, ina_3v3);

    float v5_bus = 0.0f;
    float i5_bus = 0.0f;
    float v3v3_bus = 0.0f;
    float i3v3_bus = 0.0f;
    if (ok_5v) {
      const RailCalibrationConfig& cal = calibrationForRail(INA3221_ADDR_5V);
      v5_bus = applyVoltageCalibration(ina_5v.channel[0].bus_V, cal);
      i5_bus = applyCurrentCalibration(ina_5v.channel[0].current_mA, cal);
    }
    if (ok_3v3) {
      const RailCalibrationConfig& cal = calibrationForRail(INA3221_ADDR_3V3);
      v3v3_bus = applyVoltageCalibration(ina_3v3.channel[0].bus_V, cal);
      i3v3_bus = applyCurrentCalibration(ina_3v3.channel[0].current_mA, cal);
    }

    using namespace telemetry_encode;
    const uint16_t v5_mV = encodeVoltageMv(ok_5v, v5_bus);
    const int16_t i5_mA = encodeCurrentMa(ok_5v, i5_bus);
    const uint16_t v3v3_mV = encodeVoltageMv(ok_3v3, v3v3_bus);
    const int16_t i3v3_mA = encodeCurrentMa(ok_3v3, i3v3_bus);
    const bool aht_fresh =
        ahtHealth(g_aht20.valid, g_aht20_sample_ms, now) == AhtHealth::Fresh;
    const uint8_t temp_C = encodeTempC(aht_fresh, g_aht20.temp_C);
    const bool ch1_enabled = g_channel_state[0] == control_policy::ChannelState::On &&
                             atOrAboveMv(v5_mV, CH1_ENABLED_MIN_MV);
    const bool ch2_enabled = g_channel_state[1] == control_policy::ChannelState::On &&
                             atOrAboveMv(v3v3_mV, CH2_ENABLED_MIN_MV);
    const bool thermal_warn = atOrAboveC(temp_C, THERMAL_WARN_THRESHOLD_C);
    const bool ch1_ovp = atOrAboveMv(v5_mV, CH1_OVP_THRESHOLD_MV);
    const bool ch2_ovp = atOrAboveMv(v3v3_mV, CH2_OVP_THRESHOLD_MV);
    const bool otp_trip = atOrAboveC(temp_C, OTP_THRESHOLD_C);
    const bool ocp_observable = (PIN_FAULT_CRITICAL_SUM >= 0) || g_fault_sum_valid;
    const bool ocp_sum_trip = ocp_observable && isFaultCriticalActive();

    uint8_t status = 0x00;
    status |= ch1_enabled ? STATUS_CH1_ENABLED_MASK : 0x00u;
    status |= ch2_enabled ? STATUS_CH2_ENABLED_MASK : 0x00u;
    // STATUS_CH1/CH2_CV bits stay 0 (#77): the LM2596 rails have no CC loop and
    // ILIM is only a RAM threshold, so there is no hardware source for CV/CC.
    status |= thermal_warn ? STATUS_THERMAL_WARN_MASK : 0x00u;

    uint8_t protection_flags = 0x00;
    protection_flags |= ch1_ovp ? PROT_CH1_OVP_MASK : 0x00u;
    protection_flags |= ch2_ovp ? PROT_CH2_OVP_MASK : 0x00u;
    // AW9523 P0.6/P0.7 provide a shared warning/critical summary, not per-channel
    // attribution. Preserve the existing shared OCP reporting when observable.
    protection_flags |= ocp_sum_trip ? PROT_CH1_OCP_MASK : 0x00u;
    protection_flags |= ocp_sum_trip ? PROT_CH2_OCP_MASK : 0x00u;
    // OTP comes from one board-level thermal source today; assert both channel OTP
    // bits so the display can treat it as a global thermal protection event.
    protection_flags |= otp_trip ? PROT_CH1_OTP_MASK : 0x00u;
    protection_flags |= otp_trip ? PROT_CH2_OTP_MASK : 0x00u;
    publishTelemetry(v5_mV, i5_mA, v3v3_mV, i3v3_mA, temp_C, status, protection_flags);
  }

  if (now - lastSummaryMs >= 60000) {
    lastSummaryMs = now;
    Aht20Sample periodic_sample;
    if (readAht20Now(periodic_sample)) {
      g_aht20 = periodic_sample;
      g_aht20_sample_ms = millis();
    }
    refreshIncomingRailSample();
    logHealthSummary();
  }
#if defined(FIRMWARE_BOARD_F405RG)
  g_loop_timing.record(loop_start_us, micros());
#endif
}
