# Display Project Reference

This folder captures the current starting point for the front-panel display direction inside the Development Station Power Supply project.

## Path priority

| Priority | Path | Hardware | Status |
|----------|------|----------|--------|
| **Primary** | Elecrow CrowPanel 4.3 HMI | ESP32-S3, 800×480 IPS, capacitive touch | Active — main development target |
| Secondary | Custom front-panel board + Hosyond MSP4021 | ESP32-C6, ST7796S SPI, 480×320 | Paused — revisit with replacement module |

## Current direction
The display effort is now on **two paths with a defined priority**:
- **Primary**: Elecrow CrowPanel Advance 4.3 inch HMI — main development target going forward
- **Secondary**: Custom front-panel hardware with Hosyond MSP4021 (ST7796S SPI module) — retained as a documented path but paused pending a replacement module

## Active UI improvement plan

Use FNIRSI DPS-150 / IPS3608 as visual references for an original, touch-first
800x480 interface. Our CH1 +5V and CH2 +3.3V rails remain fixed; users edit
current limits, not voltage or a manual CV/CC selector. The confirmed
[#128](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/128)
contract supersedes the earlier shared OUTPUT toggle: Main is STOP ALL only,
each channel's Detail screen owns its ON/OFF, both channels may be on, and
Setup cannot enable outputs. D9 remains separate. Unknown/error state must
not appear as confirmed OFF, and command ACK is not measured rail-state
evidence. The panel side is implemented and build-verified (see the output
control section of `crowpanel-screens-tracker.md`); bench evidence is pending.
Automatic CV/CC indication is conditional on
proven hardware behavior, not just a software threshold comparison.

The user-selected Main layout has side-by-side CH1/CH2 cards with large
vertical voltage/current/power readouts and no Energy or Input panels.
Tapping a card opens that channel's detail view: readings on the left,
its V/I graph on the right, and a touch action back to Main.

The Graph screen is being rebuilt as a Yokogawa GX-style strip recorder; see
[strip-recorder-graph-spec.md](strip-recorder-graph-spec.md) (Rev 2) for the
plan, hardware-feasibility analysis, and the D5a/D5b bucket breakdown
(supersedes the prior single D5 scope line). History scroll-back and alarm
markers are cut from scope; CSV/PC export is tracked separately in
[#84](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/84).

The [screen tracker](crowpanel-screens-tracker.md) contains the issue/PR
sequence, reference-photo approval gate, and copy-paste VS Code Copilot
session instructions. The [IPS3608 reference](../IPS3608_REFERENCE_MANUAL_KEY_SPECS.md)
is already in the repo; the user's two supplied visual references and
selected screen composition are described in the tracker. Exact product
identity is unverified and final geometry remains to be approved. No
display hardware redesign or secondary-path restart is included.

A simulated, browser-viewable 800x480 mockup for visual review is at
[mockups/crowpanel-fixed-rail-mockup.html](mockups/crowpanel-fixed-rail-mockup.html)
(baseline visual appearance and screen flow approved 2026-10-02; behavior
questions unresolved; not bench-tested; not an LVGL rendering).

The first LVGL port of the approved Main overview and single-channel detail
screens is on `display/fnirsi-dual-rail-dashboard` (#78); status and visual
differences are in the screen tracker. Build-verified only; not bench-tested.

## Active display candidate
- Elecrow CrowPanel Advance 4.3 inch HMI ESP32 display
- 800x480 IPS panel
- Capacitive touch
- ESP32-S3-WROOM-1-N16R8
- 16MB flash + 8MB PSRAM
- Suitable for Arduino, ESP-IDF, PlatformIO, and LVGL

## Official documentation links
- Product wiki:
  - https://www.elecrow.com/wiki/CrowPanel_Advance_4.3-HMI_ESP32_AI_Display.html
- Product page:
  - https://www.elecrow.com/crowpanel-advance-4-3-hmi-esp32-800x480-ai-display-ips-touch-artificial-intelligent-screen.html
- Elecrow GitHub organization:
  - https://github.com/Elecrow-RD
- Official board repository:
  - https://github.com/Elecrow-RD/CrowPanel-Advance-4.3-HMI-ESP32-S3-AI-Powered-IPS-Touch-Screen-800x480
- General CrowPanel course files:
  - https://github.com/Elecrow-RD/CrowPanel-ESP32-Display-Course-File

## Datasheet and hardware resource links
- Board resource page (includes schematics, version notes, and platform support):
  - https://www.elecrow.com/wiki/CrowPanel_Advance_4.3-HMI_ESP32_AI_Display.html#resources
- GitHub repository hardware and docs area:
  - https://github.com/Elecrow-RD/CrowPanel-Advance-4.3-HMI-ESP32-S3-AI-Powered-IPS-Touch-Screen-800x480
- Espressif ESP32-S3-WROOM module docs:
  - https://www.espressif.com/en/support/documents/technical-documents

## Notes
- The old separate TTF display repo is now reference-only and no longer the active implementation path.
- The front-panel work now lives back under the main Development Station Power Supply project.
- Custom board redesign (Phase 3) is scoped but not started — CrowPanel bring-up (Phase 4) runs first to validate the UART protocol.
- When the CrowPanel arrives, confirm the exact board revision against the Elecrow wiki version notes before selecting example code.
- The wiki indicates 5V input, LVGL support, and external interfaces for UART, I2C, audio, battery, and storage.

## Interface direction
The goal is not identical hardware. The goal is a common front-panel interface so either display path can be used from the host perspective.

**Standard decided (2026-05-27): Universal Display Interface (UDI)**
- Connector: JST XH B4B-XH-A, 4-pin (XH2.54-4P), LCSC C144394
- Pin 1: +5V (host → display), Pin 2: GND, Pin 3: DISP_UART_TX (host TX), Pin 4: DISP_UART_RX (host RX)
- Protocol: LVGL on display MCU; UART 115200 8N1; `CMD:`/`ACK:`/`ERR:`/`EVT:` framing
- Full spec: `docs/DISPLAY_INTERFACE_STANDARD.md`
- HAT Rev-B: implemented at J21 (PB10=TX, PB11=RX via USART3, 33Ω series on both lines)

---

## Custom Board Rev-1 Requirements

The custom front-panel board must be redesigned to comply with the UDI standard. The secondary-path board (ESP32-C6 + ST7796S) remains the hardware baseline; only the host interface and firmware architecture change.

### Host connector (J3) — REPLACE

| Item | Legacy (remove) | Rev-1 target |
|---|---|---|
| Connector | 2×5 IDC, 2.54mm (Conn_02x05) | JST XH B4B-XH-A, 4-pin |
| Signals | +5V, GND, SPI SCK/MISO/MOSI/CS | +5V, GND, UART_RX, UART_TX |
| ESP32-C6 role | SPI slave | UART peripheral |

### Firmware — REPLACE

| Item | Legacy | Rev-1 target |
|---|---|---|
| Graphics | TFT_eSPI / host pixel push | LVGL (display-side rendering) |
| Host link | SPI slave GPIO4–7 | UART RX/TX (GPIO assignment TBD) |
| Protocol | Raw pixel stream | `CMD:`/`ACK:`/`ERR:`/`EVT:` framing |

### What stays unchanged
- MCU: ESP32-C6
- Display panel: Hosyond MSP4021 (ST7796S, 480×320 SPI)
- Local SPI bus: TFT (GPIO10–13), touch XPT2046, SD card
- Power regulator: AMS1117-3.3

### ESP32-C6 UART pin assignment (TBD)
GPIO4/5 (previously SPI slave SCK/MISO) are available candidates for UART RX/TX. Confirm against ESP32-C6 UART peripheral matrix before committing. Document final assignment in `docs/GPIO_PINOUT.md` when redesign begins.

### Scope note
This redesign is Phase 3 — scoped as a requirements spec. KiCad work starts after CrowPanel bring-up (Phase 4) validates the UART protocol end-to-end.

## Local bring-up starter
- Local PlatformIO starter path (CrowPanel):
  - `crowpanel-43-bringup/`
- Starter is based on official Elecrow V1.2 4.3-inch example pin mapping for RGB data bus and touch I2C.
- Current code includes LVGL Splash/Setup/Main/Graph/Settings screens and
  telemetry/UDI bindings. See the screen tracker for merged versus open
  implementation work and remaining bench evidence.

## Hosyond MSP4021 (secondary path) reference
- Hardware spec, confirmed pin map, DC polarity, init sequence, and official resource links:
  - `docs/display-project/hosyond-msp4021-st7796-reference.md`
