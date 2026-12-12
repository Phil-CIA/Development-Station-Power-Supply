// ESP32-C3 SuperMini bridge (#148): PC (USB CDC) <-> F405 UART4.
//
// F405 -> PC: transparent byte copy.
// PC -> F405: line-based. Lines starting "C3:" are handled here; every other
// line is forwarded with a trailing LF. The F405 side of the link is a
// read-only CMD: subset (see stm32-bluepill-bringup/README.md).
// GPIO5/6/7 (spare links to F405 PB6/PB7/PD2) are deliberately left unconfigured.

#include <Arduino.h>

static constexpr int PIN_LINK_RX = 0;  // <- F405 PC10 (UART4 TX)
static constexpr int PIN_LINK_TX = 1;  // -> F405 PC11 (UART4 RX)
static constexpr uint32_t LINK_BAUD = 115200;
static constexpr size_t MAX_LINE = 120;  // Matches the F405 link line limit.
static const char* const FW_VERSION = "c3-bridge 0.1";

static HardwareSerial& Link = Serial1;

static char g_usb_line[MAX_LINE + 1];
static size_t g_usb_len = 0;
static bool g_usb_overflow = false;
static uint32_t g_lines_to_f405 = 0;
static uint32_t g_bytes_from_f405 = 0;
static uint32_t g_usb_overflows = 0;

static void handleLocal(const char* cmd) {
  if (strcmp(cmd, "PING") == 0) {
    Serial.println("C3:PONG");
  } else if (strcmp(cmd, "INFO") == 0) {
    Serial.printf("C3:INFO fw=%s link=%lu,8N1 rx=GPIO%d tx=GPIO%d to_f405_lines=%lu from_f405_bytes=%lu usb_overflows=%lu\n",
                  FW_VERSION, static_cast<unsigned long>(LINK_BAUD), PIN_LINK_RX, PIN_LINK_TX,
                  static_cast<unsigned long>(g_lines_to_f405), static_cast<unsigned long>(g_bytes_from_f405),
                  static_cast<unsigned long>(g_usb_overflows));
  } else {
    Serial.println("C3:ERR UNKNOWN (C3:PING, C3:INFO)");
  }
}

static void handleUsbLine(const char* line) {
  if (strncmp(line, "C3:", 3) == 0) {
    handleLocal(line + 3);
    return;
  }
  Link.write(reinterpret_cast<const uint8_t*>(line), strlen(line));
  Link.write('\n');
  g_lines_to_f405++;
}

static void pumpF405ToUsb() {
  uint8_t buf[64];
  int n;
  while ((n = Link.available()) > 0) {
    if (n > static_cast<int>(sizeof(buf))) n = sizeof(buf);
    n = Link.read(buf, n);
    if (n <= 0) break;
    Serial.write(buf, n);
    g_bytes_from_f405 += n;
  }
}

static void pumpUsbToF405() {
  while (Serial.available() > 0) {
    const char ch = static_cast<char>(Serial.read());
    if (ch == '\r') continue;
    if (ch == '\n') {
      if (g_usb_overflow) {
        Serial.println("C3:ERR line too long (dropped)");
      } else if (g_usb_len > 0) {
        g_usb_line[g_usb_len] = '\0';
        handleUsbLine(g_usb_line);
      }
      g_usb_len = 0;
      g_usb_overflow = false;
      continue;
    }
    if (g_usb_len < MAX_LINE) {
      g_usb_line[g_usb_len++] = ch;
    } else if (!g_usb_overflow) {
      g_usb_overflow = true;
      g_usb_overflows++;
    }
  }
}

void setup() {
  // Never stall the bridge when no USB host is reading.
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);
  Link.setRxBufferSize(1024);
  Link.begin(LINK_BAUD, SERIAL_8N1, PIN_LINK_RX, PIN_LINK_TX);
  // USB only: nothing is sent to the F405 at boot.
  Serial.printf("C3:BOOT %s\n", FW_VERSION);
}

void loop() {
  pumpF405ToUsb();
  pumpUsbToF405();
}
