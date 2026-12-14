#if defined(F405_UART4_LOADER)

#include <Arduino.h>
#include <Wire.h>

#include "board_pins_f405rg.h"
#include "f405_loader_output.h"
#include "f405_update_protocol.h"

static_assert(VECT_TAB_OFFSET == 0, "Loader vectors must start at the reset address");

namespace {

using namespace f405_update;
HardwareSerial Link(PIN_C3_UART_RX, PIN_C3_UART_TX);

class FlashBackend {
 public:
  const uint8_t* map(uint32_t address, size_t count) {
    if (address < 0x08000000u || count > 0x100000u ||
        address - 0x08000000u > 0x100000u - count) return nullptr;
    return reinterpret_cast<const uint8_t*>(address);
  }

  bool read(uint32_t address, uint8_t* output, size_t count) {
    const uint8_t* source = map(address, count);
    if (!source) return false;
    memcpy(output, source, count);
    return true;
  }

  bool programWord(uint32_t address, uint32_t value) {
    if ((address & 3u) || address < kJournalAddress || address > 0x080DFFFCu) return false;
    if (value == 0xFFFFFFFFu) {
      return *reinterpret_cast<const volatile uint32_t*>(address) == value;
    }
    if (HAL_FLASH_Unlock() != HAL_OK) return false;
    const HAL_StatusTypeDef result = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, value);
    const HAL_StatusTypeDef locked = HAL_FLASH_Lock();
    // The polling HAL programming path does not invalidate cached flash reads.
    FLASH_FlushCaches();
    return result == HAL_OK && locked == HAL_OK;
  }

  bool eraseSector(uint8_t sector) {
    if (sector < kActiveFirstSector || sector > kStageFirstSector + kSlotSectorCount - 1) {
      return false;
    }
    if (HAL_FLASH_Unlock() != HAL_OK) return false;
    FLASH_EraseInitTypeDef erase = {};
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    erase.Sector = sector;
    erase.NbSectors = 1;
    uint32_t failed_sector = 0;
    const HAL_StatusTypeDef result = HAL_FLASHEx_Erase(&erase, &failed_sector);
    const HAL_StatusTypeDef locked = HAL_FLASH_Lock();
    return result == HAL_OK && locked == HAL_OK;
  }
};

FlashBackend flash;
UpdateEngine<FlashBackend> engine(flash);
UpdateProtocol<FlashBackend> protocol(flash, engine);

struct OutputBackend {
  bool readReg(uint8_t reg, uint8_t& value) {
    Wire.beginTransmission(0x58);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x58, 1) != 1) return false;
    value = static_cast<uint8_t>(Wire.read());
    return true;
  }
  bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(0x58);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }
};

OutputBackend output;

[[noreturn]] void jumpToApplication() {
  const auto* vectors = reinterpret_cast<const uint32_t*>(kAppAddress);
  const uint32_t stack = vectors[0];
  const uint32_t reset = vectors[1];
  Link.end();
  Wire.end();
  __disable_irq();
  SysTick->CTRL = 0;
  SysTick->LOAD = 0;
  SysTick->VAL = 0;
  for (size_t i = 0; i < 8; ++i) {
    NVIC->ICER[i] = 0xFFFFFFFFu;
    NVIC->ICPR[i] = 0xFFFFFFFFu;
  }
  SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
  SCB->VTOR = kAppAddress;
  __DSB();
  __ISB();
  __set_CONTROL(0);
  __enable_irq();
  __asm volatile ("msr msp, %0\n\tbx %1" : : "r" (stack), "r" (reset) : "memory");
  __builtin_unreachable();
}

char line[uart4_update::kMaxLine + 1];
size_t line_size = 0;
bool dropping = false;
bool hold_loader = false;
bool startup_checked = false;
uint32_t boot_deadline = 0;
uint32_t last_safety_check = 0;

void recoverIfNeeded() {
  if (startup_checked) return;
  const UpdateResult result = engine.resume();
  if (result == UpdateResult::Io) return;
  startup_checked = true;
  if ((result == UpdateResult::Ok || result == UpdateResult::NotInstalling) &&
      engine.activeValid()) {
    boot_deadline = millis() + 5000;
  }
}

void processLine() {
  uart4_update::Frame request = {};
  if (uart4_update::parse(line, line_size, request) != uart4_update::ParseResult::Ok) {
    Link.println("ERR:UPDATE FRAME");
    return;
  }
  hold_loader = true;
  const bool safe = forceOutputsOff(output);
  if (safe) recoverIfNeeded();
  bool boot = false;
  const uart4_update::Frame reply = protocol.handle(request, safe, boot);
  char encoded[uart4_update::kMaxLine + 1];
  if (!uart4_update::encode(reply, encoded, sizeof(encoded))) return;
  Link.println(encoded);
  Link.flush();
  if (boot) jumpToApplication();
}

void pollLink() {
  while (Link.available()) {
    const char ch = static_cast<char>(Link.read());
    if (ch == '\r') continue;
    if (ch == '\n') {
      if (!dropping && line_size) processLine();
      if (dropping) Link.println("ERR:UPDATE FRAME");
      dropping = false;
      line_size = 0;
    } else if (ch < 0x20 || ch > 0x7E || line_size >= uart4_update::kMaxLine) {
      dropping = true;
    } else if (!dropping) {
      line[line_size++] = ch;
    }
  }
}

}  // namespace

void setup() {
  Wire.setSCL(I2C_SCL_PIN);
  Wire.setSDA(I2C_SDA_PIN);
  Wire.begin();
  Link.begin(115200);
}

void loop() {
  pollLink();
  const uint32_t now = millis();
  if (!startup_checked && now - last_safety_check >= 1000) {
    last_safety_check = now;
    if (forceOutputsOff(output)) {
      recoverIfNeeded();
    }
  }
  if (!hold_loader && boot_deadline && static_cast<int32_t>(now - boot_deadline) >= 0 &&
      forceOutputsOff(output) && engine.activeValid()) {
    jumpToApplication();
  }
}

#endif
