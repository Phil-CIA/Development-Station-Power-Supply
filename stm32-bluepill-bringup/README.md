# STM32 Bring-up Firmware

## Targets

- `f405rg`: active Rev-D STM32F405RG target using the as-built pin map in
  `docs/HAT_REVD_PIN_AND_SUPPORT_CONTRACT.md`.
- `bluepill_f103c8` and `bluepill_f103c8_bench`: legacy Rev-C STM32F103C8
  Blue Pill reference builds.

Board-specific GPIO and UART assignments are held in `src/board_pins_*.h`.
The F103 assignments follow `docs/STM32_BLUEPILL_PIN_TABLE.md`; the F405
assignments follow the Rev-D pin/support contract. The F405 environment
uses USB CDC on PA11/PA12 with PA9 VBUS sensing as its only console. USART3
UDI remains on PB10/PB11. UART4 on PC10/PC11 initializes at 115200 without
sending boot text to the C3; PB6/PB7/PD2 stay unconfigured.

On the F405 USB console, `BOOTLOG` replays startup output missed during USB
enumeration. `BUDGET` reports main-stack high-water and max/avg `loop()` time;
see the [measurement limits](../docs/FIRMWARE_DEVELOPMENT_PLAN.md#rev-d-f405-flash-and-runtime-budgets-wp5).

The F405 starts the fitted 8 MHz HSE crystal before USB initialization and
uses it for 168 MHz SYSCLK and 48 MHz USB. If HSE times out, the HSI PLL
keeps the same nominal frequencies so the application can boot. Native USB
on HSI is best-effort: enumeration does not qualify USB timing. `CLOCK`
and `BOOTLOG` report `CLOCK source=HSE` or
`CLOCK source=HSI reason=HSE_TIMEOUT usb_timing=unqualified`. If native USB
is unavailable, query `CMD:GET CLOCK` through the SuperMini USB port instead.
See the [Rev-D clock bench check](../docs/FIRMWARE_DEVELOPMENT_PLAN.md#rev-d-f405-usb-clock-bench-check-152).

## Rev-D isolated bench diagnostics

The independent projects below are narrow test images, not the main
`f405rg` application. They use ST-Link and PlatformIO `ststm32@19.7.0`;
the LED, USB, and I2C tests use Adafruit NeoPixel `1.12.3`. USB projects use
native CDC at 115200 baud.
Build from the repository root with, for example,
`pio run -d stm32-bluepill-bringup\revd_i2c_test_project`.
Upload only after reviewing the connected hardware and power state.

| Project | Behavior |
|---|---|
| `revd_led_test_project` | Blinks two low-brightness WS2812B pixels on PB12. |
| `revd_usb_test_project` | Blinks the pixels and sends a USB CDC heartbeat and serial echo. |
| `revd_i2c_test_project` | Blinks the pixels, reads the AHT20 on PB8/PB9 at 100 kHz, and periodically probes addresses `0x40`, `0x41`, and `0x58`. It can initialize the AHT20 if uncalibrated; it sends no INA3221 or AW9523 register commands and does not initialize rail-control outputs. |
| `revd_udi_test_project` | Standalone display-link diagnostic; Setup GETs receive diagnostic-only ACKs. A CrowPanel round trip was observed; see its [behavior and limits](revd_udi_test_project/README.md). |

The latest F405 image flashed in this bring-up was the isolated UDI diagnostic.
Its ACKs do not report output states or current limits. The earlier I2C
diagnostic's ACKs alone do not prove device identity or readings. See the
[bench record](../docs/FIRMWARE_DEVELOPMENT_PLAN.md#rev-d-f405-initial-bench-record)
for observations and open gates.

## F405 output indicators

The main `f405rg` application assigns D12 to CH1 and D13 to CH2 on the PB12
WS2812B chain. Green means the channel command was confirmed ON, blue means
confirmed OFF, amber means the channel or AW9523 fault sample is unknown, and
red means the sampled shared fault input is active. Red has precedence.
Brightness is limited to 16/255 and updates occur only when a color changes.
These colors report command/write-readback state, not measured output voltage;
the AW9523 fault input is polled each second and becomes unknown after 1500 ms
without a successful sample. Reset, bootloader, or an MCU halt cannot be
annunciated by firmware. Regulator-board D15 (AW9523 P1.0/D9) flashes for
80 ms after each successful one-second AW9523 sample; it confirms recent
regulator I2C communication only. F405 manual `D9ON`/`D9OFF` commands are
disabled. The SuperMini onboard LED remains unchanged, and neither indicator
policy has been bench-accepted.

## Rev-C F103 Blue Pill bring-up (legacy reference)

This section records the historical STM32F103C8 (Blue Pill) bring-up baseline.

## Behavior

- Forces control outputs low at startup:
  - PA0 = ISET_MPU_5V
  - PA1 = ISET_MPU_3V3
  - PA2 = ISET_MPU_Channel_3
- Blinks PC13 status LED every 1 second.
- Uses USART1 (`Serial1`) for the F103 console.
- Emits extended binary telemetry on USART3 via `HardwareSerial SerialU3(PB11, PB10)` at 115200.

## Historical role

- The Blue Pill was the controller for Rev-B bypass worksheet command checks.
- The shared command shell lives in `src/main.cpp`.

## Command shell

Both F103 profiles include:

- `HELP`, `DIAG`
- `D9ON`
- `D9OFF`
- `CALSHOW`, `CFGSHOW`, `CALSET`, `CFGSAVE`, `CFGLOAD`, `CFGRESET`, `CFGERASE`

The full-bench profile (`bluepill_f103c8_bench`) additionally includes:

- `FTEST`, `AHTNOW`, `AHTRESET`, `SRTEST`, `D9FLASH`
- `HBON`, `HBOFF`
- `Q1ON`
- `Q1OFF`
- `Q2ON`
- `Q2OFF`
- `Q3ON`
- `Q3OFF`
- `Q4ON`
- `Q4OFF`
- `Q5ON`
- `Q5OFF`
- `Q9ON`
- `Q9OFF`
- `Q39ON`
- `Q39OFF`
- `Q612ON`
- `Q612OFF`
- `QSTATE`
- `QSEQ`
- `INAPROBE`, `INANOW`, `INARAILS`, `INADIAG`
- `AWPROBE`, `AWMODE`, `AWHB`, `AWP10ON`, `AWP10OFF`, `Q9DIAG`
- `FAULTDIAG`

Both profiles retain the display-over-UDI command channel on USART3:

- `CMD:OUTPUT ON|OFF`
- `CMD:ILIM CH1|CH2 <mA>`
- Responses: `ACK:...` / `ERR:...` / `EVT:...`

The compact profile responds with an unsupported-command error for full-bench-only commands. Shared runtime, persistence, fault handling, and UDI behavior remain enabled in both profiles.

F405 (`f405rg`) also serves a **read-only** link to the ESP32-C3 SuperMini on
UART4 (PC10 TX / PC11 RX, 115200 8N1, no boot text; #148). Same `CMD:` framing
and 120-character line limit as UDI; replies go back to the C3:

- `CMD:PING` → `ACK:PONG`
- `CMD:ECHO <text>` → `ACK:ECHO <text>` (case preserved)
- `CMD:GET CLOCK` → `ACK:` followed by the same clock status as USB `CLOCK`
- `CMD:GET OUTPUT|STATE|ILIM CH1|ILIM CH2` → same `ACK:` payloads as UDI
- `CMD:OUTPUT ...`, `CMD:STOP ALL`, `CMD:ILIM CHx <mA>` → `ERR:READONLY` (nothing on this link changes outputs, limits or config)
- other → `ERR:UNKNOWN CMD`; no `CMD:` prefix → `ERR:FORMAT need CMD:`; over-long line → `ERR:FORMAT line too long`

The USB console `C3` command prints `rx_lines`, `err_replies` and `overflows`.
The C3 side is `esp32c3-supermini-bridge/`. The f405rg env raises the core UART
RX/TX buffers to 256 bytes so a link line survives the ~94 ms AHT20 loop stall.

Range pair notes:
- `Q1ON` / `Q1OFF` drive AW9523 `P0.2` (`ESP- GPIO 5V Low`) for the Q1/Q7 gate path.
- `Q2ON` / `Q2OFF` drive AW9523 `P0.1` (`ESP- GPIO 5V Hi`) for the Q2/Q8 gate path.
- `Q3ON` / `Q3OFF` drive only AW9523 `P0.0` (`ISET_MPU_5V`) for isolated Q3-path testing.
- `Q39ON` / `Q39OFF` drive AW9523 `P0.0` (`ISET_MPU_5V`) and `P0.5` (`ISET_MPU_3V3`) together for the Q3/Q9 test path.
- `Q4ON` / `Q4OFF` drive AW9523 `P0.4` (`ESP- GPIO 3V3 Low`) for the Q4/Q10 gate path.
- `Q5ON` / `Q5OFF` drive AW9523 `P0.3` (`Channel 3 Hi-Range`) for the Q5/Q11 gate path.
- `Q612ON` / `Q612OFF` drive AW9523 `P0.1` (`ESP- GPIO 5V Hi`) for the Q6/Q12 test path.
- `QSTATE` prints AW9523 `P0` output/config register state and decoded ON/OFF state, including separate Q3 (P0.0) and Q9 (P0.5) lines.
- `QSEQ` runs the full test sequence with tagged snapshots: baseline, Q3/Q9 OFF/ON/OFF, then Q6/Q12 OFF/ON/OFF, including INA rail summaries after each step.
- If AW9523 is unavailable, range commands automatically fall back to the legacy SR emulation path.

AW9523 mode notes:
- Control commands force AW9523 into GPIO + push-pull mode before writing outputs.
- `AWMODE` explicitly reapplies and prints mode registers (`GCR`, `LEDMODE_P0`, `LEDMODE_P1`) for bench verification.
- `FAULTDIAG` samples P0.6/P0.7, prints read success, INT before/after, and
  the last shared fault event. Failure prints `NA` for both inputs. The command
  uses the normal fault/event path and writes no AW configuration or output
  registers, but the P0 input read acknowledges the P0 interrupt (AW9523B
  datasheet p. 11) and can update the cached fault state and emit an event.
  An interrupt caused by a transient that has already cleared may be
  acknowledged without revealing that transient.
  `sample=OK` means the I2C read succeeded, not that pin configuration or
  wiring is verified; INT levels and an idle sample do not prove fault
  assertion/clear or interrupt delivery. This command requires firmware
  containing it and separately approved operation; it does not enable outputs.

## Telemetry

- Current bring-up firmware publishes an extended UART frame once per second.
- Frame payload carries:
  - CH1 (+5V) voltage/current
  - CH2 (+3.3V) voltage/current
  - temperature
  - status byte
  - protection flags byte

## Bench connections

- Flash path: ST-Link using `upload_protocol = stlink`
- Debug shell: USART1/CH340 path at 115200 8N1
- Historical monitor port in prior captures: COM7

## Build

Build the Rev-C environment:

`platformio run -d stm32-bluepill-bringup -e bluepill_f103c8`

Build the full-bench F103 profile:

`platformio run -d stm32-bluepill-bringup -e bluepill_f103c8_bench`

From the repository root in VS Code on Windows, use **Terminal: Run Task...**
and select **Issue #100: Build F103 full-bench (no upload)**. This task maps
the repository to an available temporary drive letter before invoking
PlatformIO, avoiding the Windows path-with-spaces failure seen while
archiving Adafruit BusIO. The separate **Issue #100: Upload F103 full-bench
via ST-Link** task flashes the board. The **Issue #100: Monitor Blue Pill
console (COM7)** task opens its 115200-baud serial console.

Build the Rev-D target:

`platformio run -d stm32-bluepill-bringup -e f405rg`

## F103 flash budgets

The compact `bluepill_f103c8` image is limited to 52,428 bytes of complete
loadable image size; `bluepill_f103c8_bench` may use up to the 65,536-byte
F103 capacity. CI checks the `firmware.bin` length against the ELF load span,
validates ELF load-segment placement in the F103 flash region, reports
PlatformIO's flash metric separately, and runs the checker unit tests.
The static RAM check enforces the F103's 20,480-byte `.data/.bss` capacity;
it does not establish runtime stack/heap headroom.
The F405 target uses USB CDC and is not subject to
the F103 image budgets.

The profiles and limits are build-verified; the new profile binaries have not
been bench-validated. Historical bench observations do not establish validation
of these binaries. See `docs/FIRMWARE_DEVELOPMENT_PLAN.md` for the current
issue #101 evidence and remaining limits.

## Upload (ST-Link)

`platformio run -d stm32-bluepill-bringup -e bluepill_f103c8 -t upload`
