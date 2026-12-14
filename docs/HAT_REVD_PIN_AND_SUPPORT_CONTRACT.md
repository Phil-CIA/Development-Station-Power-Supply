# HAT Rev-D F405 Pin and Minimum-Support Contract

**Reconciliation (2026-10-16):** the October 15 user decisions in
[#126](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/126)
supersede the interface allocation below. The current architecture is F405RG
plus the actual Teyleten Robot SuperMini, native F405 USB CDC replacing CH340,
and a UART4 link for a future custom F405 loader (PC10 TX to GPIO0 RX /
PC11 RX from GPIO1 TX). PB6/PB7/PD2 are spare links to C3 GPIO5/6/7;
PC0/PC1 are unconnected. Do not wire CH340 to PB6/PB7 or add a PC13 status LED
based on the historical table. The as-built pin map below, extracted from the
preserved `My_Edits` netlist, is the current pin contract; the frozen table
further down is historical.
For limited initial hardware observations, see the
[F405 bench record](FIRMWARE_DEVELOPMENT_PLAN.md#rev-d-f405-initial-bench-record).
See [current handoff](HAT_CONTROLLER_EVALUATION.md).

## As-built My_Edits pin map (2026-12-12)

Extracted with KiCad CLI 10.0.6 from the committed
`DSP-Regulator-HAT-Rev_D_My_Edits.kicad_sch` (101 nets). This is schematic
connectivity; the refilled PCB DRC reports 0 unconnected items and 4
value-only parity warnings (see the
[Rev-D README](../hardware/kicad/dsp-regulator-hat-rev-d-full/README.md#my_edits-verification-record-2026-12-12-retrospective)).
"Firmware" refers to `board_pins_f405rg.h` and `main.cpp` under
`stm32-bluepill-bringup/src/`, including the #126 WP2 source changes.

| F405 pin (LQFP64) | Net → endpoint | Firmware use | Status |
|---|---|---|---|
| PA5/PA6/PA7 (21–23) | SPI SCK/MISO/MOSI → U12 W25Q128 | SPI1 | Match |
| PA8 (41) | `Memory_CS` → U12.1 | `PIN_FLASH_CS` | Match |
| PA9 (42) | VBUS divider R4 4.7 kΩ / R6 10 kΩ | USB VBUS detect (`USBD_VBUS_DETECTION_ENABLE`) | Match |
| PA11/PA12 (44/45) | `UD_-`/`UD_+` → D14 USBLC6 → J8 USB-C | USB CDC, sole F405 console | Match; WP2 bench check pending |
| PA13/PA14 (46/49) | SWDIO/SWCLK → J1, J2 | SWD | Match |
| NRST (7), BOOT0 (60), PB2 (28) | NRST pull-up/cap/S1; BOOT0 and PB2 10 kΩ pull-downs | — | Match |
| PH0/PH1 (5/6) | Y1 8 MHz + C5/C6 33 pF | HSE crystal feeds the SYSCLK and USB PLL; HSI on startup timeout | Five initial HSE starts, forced HSI fallback, and a controlled F405-native-USB HSE recovery passed. Earlier recovery reported CH1 ON (~5 V) over SuperMini USB; anomaly was not reproduced and cause is unknown. Final shutdown check is unverified (#152) |
| PB8/PB9 (61/62) | I2C → U13 AHT20, J10 hub, J18 regulator; 4.7 kΩ pull-ups | I2C1 | Match |
| PB10/PB11 (29/30) | `DISP_UART_RX`/`DISP_UART_TX` via R79/R77 33 Ω → CrowPanel UDI | USART3 | Match |
| PB12 (33) | `Status_LED` → D12 WS2812B DIN | `PIN_STATUS_LED`; D12=CH1, D13=CH2 output-state pixels (#125) | Match |
| PB14 (35) | `AW9523_INT` → J18.4 | `PIN_AW9523_INT` | Match (bench-verified) |
| PB5 (57) | `Fan PWM` → R63 → Q9 gate | Not defined | Unused by firmware (pin floats; R64 holds fan OFF) |
| PB13 (34) | `Fan_Tach` ← J7.3, 10 kΩ pull-up | Not defined | Unused by firmware |
| PC10 (51) | `TXD_ESP` → U2 GPIO0 (C3 RX) | UART4 TX (`SerialC3`), 115200 8N1, no boot text; replies on the read-only C3 `CMD:` link (#148) | Match; custom loader deferred |
| PC11 (52) | `RXD_ESP` ← U2 GPIO1 (C3 TX) | UART4 RX, 115200 8N1; read-only `CMD:` link (PING/ECHO/GET; writes → `ERR:READONLY`) | Match; custom loader deferred |
| PB6 (58) | `C3_F405_SPARE1` ↔ U2 GPIO5 | Unconfigured (reset/Hi-Z) | Match (spare); USART1 console removed |
| PB7 (59) | `C3_F405_SPARE2` ↔ U2 GPIO6 | Unconfigured (reset/Hi-Z) | Match (spare); USART1 console removed |
| PD2 (54) | `C3_F405_SPARE3` ↔ U2 GPIO7 | Unconfigured (reset/Hi-Z) | Match (spare) |
| PC0/PC1 (8/9) | Unconnected | Not defined or configured | Match |
| PA15, PB3, PB4, PA10, PC12–PC15 | J19 2×5 1.27 mm expansion header (with +3.3 V and GND) | Not used | Spare |
| PA0–PA4, PB0, PB1, PB15, PC2–PC9 | Unconnected | Not used (`-1` where defined) | Match |

C3 (U2) other connections: 5V pin on `+5V_Boot`, GND; its 3.3V pin and
GPIO2/3/4/8/9/10/20/21 are unconnected. The F405 cannot reset the C3 or
force its download mode.

The F405 LED policy uses the two HAT pixels for the last confirmed CH1/CH2
command state, not terminal-voltage measurement. See the #125 entry in the
[firmware plan](FIRMWARE_DEVELOPMENT_PLAN.md#issue-125--existing-hat-led-policy-implementation-in-progress)
for color precedence and limitations. The SuperMini's onboard LED path remains
unverified and is not driven by this firmware.

## Historical support contract and evidence

The remaining sections preserve the October 13-14 review of the support-only
project and earlier integration starter. Their "frozen", "confirmed", and
unselected/deferred descriptions are historical, not a freeze of the latest
user design. Package/support data remain useful reference material, but no
connectivity or part qualification is established for the latest schematic.

**Historical scope update (2026-10-13):** STM32F405RG remains the selected and
locked controller. Native USB is deferred to a later HAT revision, and no
Wi-Fi module/interface is selected. The C3 and USB pins/support circuits in
this contract are candidate reservations only; they are not active firmware
interfaces or approved product requirements. The F405 firmware target keeps
native USB CDC and the candidate C3 UART disabled by default. The user has
also provided a separate schematic interpretation; make it available for
review before KiCad integration. Ask the user before any KiCad edits.

The F405RG control-pin allocation and MCU support values remain the baseline
for schematic implementation. Session 4 captured a separate MCU support-sheet
project; KiCad ERC reports 0 errors and 0 warnings, and the exported netlist
passed a pin-by-pin review. The sheet is not routed or fabrication-ready and
does not change the Rev-C pin contract. Session 3's PC0/PC1 C3 controls and
the USB allocation below are earlier candidates, not selected interfaces.

An independent editable **partial integration**, not a complete full-HAT
schematic, lives in `hardware/kicad/dsp-regulator-hat-rev-d-full/`. Its HAT
sheet now uses the user's exact 2026-09-21 source selection; the earlier
PR112 repo-source pass is superseded. Current full-project evidence is
**95 components / 107 nets and 0 ERC errors / 64 warnings**. The support-only
0/0 result above is not a full-HAT ERC claim. The HAT sheet, controller
support, source boundary and latest checks are recorded below.

The preliminary 64-pad comparison between this contract and the session-4
support-sheet netlist is in [`F405_PAD_LEDGER.md`](F405_PAD_LEDGER.md).
It is not a review of the user's separate signal-flow schematic, which is
not available in the active worktree.

Selected controller: bare STM32F405RG LQFP64. Wi-Fi module/interface and
native USB remain unselected/deferred as stated above. See
[controller decision](HAT_CONTROLLER_EVALUATION.md).

## Confirmed interface decisions

- The HAT is supply-powered. Native USB is deferred; the earlier USB candidate
  must not power or backfeed the HAT if reconsidered in a later revision.
- No Wi-Fi coprocessor or STM32-to-radio link is selected. Any future link
  must remain separate from UDI and CH340 debug.
- The user identifies J3 as the F405 JTAG header. Preserve full JTAG-capable
  pad access as well as SWD on the programming interface until the user's
  schematic and exact J3 pinout are reviewed. Programming/recovery must remain
  independent of USB and Wi-Fi firmware.
- Continue compatible Rev-C work separately; do not replace its design files.

## Frozen STM32 pin allocation

LQFP64 pin numbers were cross-checked against ST DS8626 Rev. 9, Table 7.
Alternate functions were checked against Table 9; citations below apply to
each allocation row. `DS-PIN` means Table 7, pp. 47–58; `DS-AF` means Table 9,
pp. 62–71. The allocation is frozen as a design contract, not evidence that
any Rev-D net is routed.

| Function | F405 pin | LQFP64 pin | Peripheral / mode | Reset/boot safe state and external bias | Evidence |
|---|---|---:|---|---|---|
| 5V control | PA0 | 14 | GPIO | High-Z during reset; 10 kΩ pull-down holds LOW/inactive. Firmware must preload LOW before output mode. | DS-PIN |
| 3V3 control | PA1 | 15 | GPIO | High-Z during reset; 10 kΩ pull-down holds LOW/inactive. Firmware must preload LOW before output mode. | DS-PIN |
| Free spare | PA2 | 16 | Unused GPIO | High-Z during reset and normal operation; no external bias required. Leave unconnected and do not configure as a CH3 control; Rev-D has no CH3 MCU control. | DS-PIN |
| Shift-register latch | PA4 | 20 | GPIO; SPI1 NSS unused | Reset LOW; 10 kΩ pull-down. Load the all-off shift-register word before the first latch pulse. | DS-PIN; DS-AF (PA4/NSS) |
| SPI clock | PA5 | 21 | SPI1 SCK, AF5 | Reset Hi-Z; 47 kΩ pull-down gives SPI mode 0 idle LOW. | DS-PIN; DS-AF (AF5) |
| SPI input | PA6 | 22 | SPI1 MISO, AF5 | Input during reset; no external bias required. | DS-PIN; DS-AF (AF5) |
| SPI output | PA7 | 23 | SPI1 MOSI, AF5 | Reset Hi-Z; 47 kΩ pull-down keeps the line LOW until selected. | DS-PIN; DS-AF (AF5) |
| W25Q128 chip select | PA8 | 41 | GPIO | Reset HIGH/inactive; 10 kΩ pull-up to 3.3 V. Firmware preloads HIGH before SPI starts. | DS-PIN |
| CH340 debug TX | PB6 | 58 | USART1 TX, AF7 | UART idle HIGH; 10 kΩ pull-up. | DS-PIN; DS-AF (AF7) |
| CH340 debug RX | PB7 | 59 | USART1 RX, AF7 | Input idle HIGH; 10 kΩ pull-up. This displaces the Rev-C AW9523 interrupt from PB7. | DS-PIN; DS-AF (AF7) |
| AW9523 interrupt | PC4 | 24 | GPIO / EXTI4 | Input; 10 kΩ pull-up to the AW9523 logic rail for its active-low open-drain interrupt. | DS-PIN |
| UDI host TX | PB10 | 29 | USART3 TX, AF7 | UART idle HIGH; 10 kΩ pull-up to the shared 3.3 V logic rail. | DS-PIN; DS-AF (AF7) |
| UDI host RX | PB11 | 30 | USART3 RX, AF7 | Input idle HIGH; 10 kΩ pull-up to the shared 3.3 V logic rail. | DS-PIN; DS-AF (AF7) |
| I2C clock | PB8 | 61 | I2C1 SCL, AF4 | Open-drain bus idle HIGH; 4.7 kΩ pull-up to 3.3 V, sized again for final bus capacitance. | DS-PIN; DS-AF (AF4) |
| I2C data | PB9 | 62 | I2C1 SDA, AF4 | Open-drain bus idle HIGH; 4.7 kΩ pull-up to 3.3 V, sized again for final bus capacitance. | DS-PIN; DS-AF (AF4) |
| Fan control | PB5 | 57 | GPIO / TIM3_CH2, AF2 | High-Z during reset; 10 kΩ pull-down at the MOSFET gate holds fan OFF. No tach input is allocated. | DS-PIN; DS-AF (AF2) |
| Candidate Wi-Fi link TX | PC10 | 51 | UART4 TX, AF8 | Reserved candidate only; no module/link selected or enabled. | DS-PIN; DS-AF (AF8) |
| Candidate Wi-Fi link RX | PC11 | 52 | UART4 RX, AF8 | Reserved candidate only; no module/link selected or enabled. | DS-PIN; DS-AF (AF8) |
| Candidate radio reset | PC0 | 8 | GPIO, open-drain | Earlier C3 candidate assignment only; do not configure until a module/interface is selected. | DS-PIN |
| Candidate radio boot | PC1 | 9 | GPIO, open-drain | Earlier C3 candidate assignment only; do not configure until a module/interface is selected. | DS-PIN |
| Deferred USB VBUS sense | PA9 | 42 | OTG_FS_VBUS input | Hardware/software candidate for a later revision; not used in current firmware. | DS-PIN |
| Deferred USB D− | PA11 | 44 | OTG_FS_DM, AF10 | Candidate only; native USB deferred. | DS-PIN; DS-AF (AF10) |
| Deferred USB D+ | PA12 | 45 | OTG_FS_DP, AF10 | Candidate only; native USB deferred. | DS-PIN; DS-AF (AF10) |
| USB ID reservation | PA10 | 43 | OTG_FS_ID function unused | Device-only candidate; leave unconnected and do not enable USB host/ID behavior. | DS-PIN; DS-AF (AF10) |
| JTAG TMS / SWD data | PA13 | 46 | JTMS / SWDIO, AF0 | Preserve on J3; supports JTAG TMS and SWDIO. No user circuit or external pull. | DS-PIN; DS-AF (AF0) |
| JTAG TCK / SWD clock | PA14 | 49 | JTCK / SWCLK, AF0 | Preserve on J3; supports JTAG TCK and SWCLK. No user circuit or external pull. | DS-PIN; DS-AF (AF0) |
| JTAG TDI | PA15 | 50 | JTDI, AF0 | Reserve for full JTAG access on J3; unused if debugger operates in SWD mode. | DS-PIN; DS-AF (AF0) |
| JTAG TDO / optional SWO | PB3 | 55 | JTDO / TRACESWO, AF0 | Preserve for full JTAG TDO; SWO is an alternate debug use. Do not use as SPI1 SCK. | DS-PIN; DS-AF (AF0) |
| JTAG reset | PB4 | 56 | NJTRST, AF0 | Preserve for full JTAG access on J3; unused if debugger operates in SWD mode. | DS-PIN; DS-AF (AF0) |
| Status LED | PC13 | 2 | GPIO, active-low | Reset Hi-Z; 10 kΩ pull-up keeps LED OFF. Limit LED sink current to 2 mA pending package current review. | DS-PIN |
| HSE crystal | PH0 / PH1 | 5 / 6 | OSC_IN / OSC_OUT | Reserve exclusively for the crystal and its two ground-referenced load capacitors. | DS-PIN |
| Boot configuration | BOOT0 / PB2 (BOOT1) | 60 / 28 | Boot straps | Fit 10 kΩ pull-down on each. Normal boot is BOOT0=0; recovery boot raises BOOT0 while PB2 stays LOW. | DS-PIN |

The LOW defaults for the ISET controls follow the existing firmware's
initialization intent. The Rev-C schematic/netlist source conflict remains
an explicit uncertainty:
confirm the integrated Rev-D control polarity and all-off shift-register
word against the selected circuit source before accepting its safe states.
Passive pulls define reset behavior; they do not replace hardware interlocks
or protection.

### Peripheral resource conflict check

- The selected pins support SPI1 AF5, USART1/USART3 AF7, UART4 AF8, I2C1 AF4,
  TIM3_CH2 AF2, USB OTG FS AF10, and JTAG/SWD/SWO AF0 with no pin mux overlap
  (DS8626 Table 9, pp. 62–71).
- PA4 is used as a GPIO latch, not SPI1 hardware NSS. PB5 is TIM3_CH2, not
  SPI1 MOSI or I2C1_SMBA. USART3 stays on PB10/PB11 while UART4 uses PC10/PC11.
- Keep PA13/PA14/PA15/PB3/PB4 reserved for JTAG/SWD/debug; do not assign
  them to application I/O merely because a particular programming session
  uses SWD mode.
- If DMA is enabled, the following RM0090 Rev. 19 Tables 42–43 stream/channel
  choices are mutually distinct: SPI1 RX DMA2 Stream 0 Channel 3 / TX Stream
  3 Channel 3; USART1 RX DMA2 Stream 2 Channel 4 / TX Stream 7 Channel 4;
  USART3 RX DMA1 Stream 1 Channel 4 / TX Stream 3 Channel 4; UART4 RX DMA1
  Stream 2 Channel 4 / TX Stream 4 Channel 4 (pp. 307–308). No DMA stream
  collision is present in this candidate allocation.
- TIM3_CH2 is the only allocated TIM3 channel. No timer conflict is present
  in this map; the PWM frequency and any future timer/timebase use remain
  firmware integration decisions.

## Minimum-support values for schematic capture

| Circuit block | Frozen target values / connection | Evidence and remaining qualification |
|---|---|---|
| Exact MCU | STM32F405RGT6, LQFP64; retain the LQFP64 pin assignments above. | DS8626 Rev. 9 Table 7, pp. 47–58. Verify selected ordering code and footprint before capture. |
| Digital power | 100 nF ceramic at each VDD pin, plus 4.7 µF local bulk on the 3.3 V MCU rail; VSS to the common ground plane. | AN4488 §2.2, p. 8. Confirm regulator headroom for any later radio candidate and capacitor DC-bias derating. |
| Analog power | VDDA from 3.3 V through a 0 Ω link (ferrite option only if analog-noise review requires); 100 nF + 1 µF local bypass; VSSA to common ground. | AN4488 §2.2, p. 8. No separate floating analog ground. |
| Internal regulator | VCAP_1 (pad 31) and VCAP_2 (pad 47): one 2.2 µF low-ESR ceramic (ESR <2 Ω) from each pin to GND; no other load. | AN4488 §2.2, p. 8. Place each capacitor adjacent to its pin. |
| Backup domain | VBAT (pad 1) tied to VDD/3.3 V when no backup battery is fitted; do not leave it floating. | AN4488 §2.1.2, p. 7. Add a local 100 nF bypass if required by the final layout. |
| HSE clock | 8.000 MHz crystal, target ±20 ppm and CL=8 pF; start with two 10 pF C0G/NP0 load capacitors to GND. Firmware PLL target: PLLM=8, PLLN=336, PLLP=2, PLLQ=7 (168 MHz SYSCLK and 48 MHz USB). | AN4488 §4.1.1, p. 27 and crystal-load calculation, p. 26. 10 pF assumes about 3 pF stray capacitance; recalculate from the selected crystal datasheet/layout and validate oscillator startup before fabrication. |
| Reset | NRST (pad 7): 10 kΩ pull-up to 3.3 V, 100 nF to GND, reset switch and SWD header able to pull low. | AN4488 §2.3.5, p. 14, and reference design, p. 58. Confirm release timing with the selected reset supervisor/debugger circuit. |
| Boot/recovery | BOOT0: 10 kΩ pull-down; PB2/BOOT1: 10 kΩ pull-down; provide a jumper/test point to raise BOOT0 for system-memory recovery. | AN4488 §5.1, p. 30, and reference design, p. 58. Normal boot selects main Flash. |
| Programming/debug | Preserve the user's J3 JTAG header intent. Route JTAG TMS/TCK/TDI/TDO/nTRST and shared NRST, GND, and target 3.3 V reference; PA13/PA14 also provide SWDIO/SWCLK. Exact connector pinout and footprint must be checked against the user's schematic. Debugger must not source target power. | DS8626 Table 7, pp. 47–58; keep the F405 as the sole board-power source. |
| Deferred USB connector candidate | Earlier candidate: GCT USB4105-GF-A Type-C, USB 2.0, with 5.1 kΩ Rd on CC and connector shield bonded at the receptacle. Native USB is deferred and this is not an approved BOM. | [GCT USB4105-GF-A](https://gct.co/connector/usb4105-gf-a). Requalify if USB is selected for a later HAT revision. |
| Deferred USB protection/VBUS candidate | Earlier candidate: ST USBLC6-2SC6 and PA9 VBUS-sense divider. VBUS must never connect to a HAT supply rail if reconsidered. | [ST USBLC6-2](https://www.st.com/en/protections-and-emi-filters/usblc6-2.html); [ST VBUS-sensing guidance](https://community.st.com/stm32-mcus-60/management-of-vbus-sensing-for-usb-device-design-93); [AN4879](https://www.st.com/resource/en/application_note/dm00296349-usb-hardware-and-pcb-guidelines-using-stm32-mcus-stmicroelectronics.pdf). Not active in current firmware. |
| Wi-Fi module candidate | Earlier candidate: bare ESP32-C3-MINI-1U with external antenna and PC0/PC1 control assignments. No module/interface is currently selected. | Reassess power, RF, GPIO, UART, recovery, and authority requirements after a module is selected. |
| UART interfaces | CH340 debug (USART1) and UDI (USART3) are the selected firmware links. UART4 is a reserved candidate only. | Verify final interface circuits, series protection, and startup behavior in schematic review. |

## Remaining uncertainties and gates

- The known LED/fan discrepancy is unresolved. User-provided current context:
  the AW9523 is on the regulator board, and D9 is an 0805 yellow LED driven
  through AW9523 P1.0. Firmware's D9 path currently uses AW9523 P1.0 first
  with a shift-register fallback, while the Rev-C pin contract maps PB5 to
  Q9/J7 as the fan path. Do not treat D9 as fan control or claim the PB5 path
  is implemented/validated until the user's schematic interpretation and
  signal flow are reviewed. No KiCad edits are authorized without asking.
- The earlier C3-MINI-1U proposal and PC0/PC1 assignments are not a current
  module selection. Select a Wi-Fi module/interface before treating those pins,
  power, RF, or boot/reset details as requirements.
- Rev-C ISET control polarity, fault routing, and the shift-register all-off
  word remain unverified because of source conflicts. Per user direction,
  these are not prerequisites to starting Rev-D integration: treat existing
  circuits as reuse candidates and replace them as integration review
  requires. Do not describe these safe states as verified or release them
  without resolving the applicable Rev-D behavior. Confirm integrated ISET
  polarity and the all-off word against selected circuit sources before
  claiming the corresponding safe behavior.
- **Production-source record (non-blocking, 2026-10-09):** the user selected the
  2026-08-28 HAT PCB and its same-day Gerber/drill files as the manufacturing
  reference. KiCad reports that PCB as 50.00 x 100.00 mm with 57 components;
  the repository PCB is 100.00 x 102.57 mm with 163 components. The supplied
  folder's editable schematic is dated 2026-09-21 and its exported netlist
  (57 components, 83 nets) differs from the repository schematic/netlist
  (64 components, 105 nets). User direction (2026-10-10): use the exact
  supplied 2026-09-21 `DSP-Regulator-HAT-RevC.kicad_sch` file as the Rev-D HAT
  reuse baseline; its SHA-256 and transformed endpoints are in the full
  project's README. This selected design source is not evidence that either
  schematic matches the manufacturing files or physical HAT. Operator report:
  no known HAT issues during prior use; most circuitry was plug-and-play, but
  the ESP32 and fan were not tested. Treat this as history, not bench evidence.
  Rev-D replaces the Blue Pill and current ESP32-C3; this does not resolve the
  production-source mapping. The user has decided this mismatch is
  non-blocking for continuing Rev-C work: use the supplied production PCB and
  Gerber/drill set as the manufacturing reference, while leaving physical
  identity and schematic-to-release correlation explicitly unresolved.
- **Bench scope (user direction, 2026-10-09):** no full Rev-C requalification
  is requested before integration; prior circuits are assumed usable unless
  source or integration review calls for replacement. The only specific
  remaining Rev-C bench check identified is the untested fan path. It may be
  done after the memory-free-up session and does not block session 5.
  Do not test the old ESP32-C3 for reuse; Rev-D replaces it and must validate
  its new module/interface separately.
- The chosen crystal's exact manufacturer part and load must be checked
  against its datasheet and final PCB parasitics. The 8 MHz / CL=8 pF /
  2×10 pF target is not startup- or USB-bench-validated.
- Verify PA9 VBUS sensing with both HAT-powered and HAT-unpowered cable
  insertion, including VBUS maximum and divider tolerance. USB routing,
  connector footprint, ESD placement, and signal-integrity review remain open.
- Confirm the reset-capacitor release time, regulator headroom, VDDA noise,
  PC13 sink-current margin, and fan PWM frequency during schematic/firmware
  integration.
- The session-4 support sheet is schematic-only and predates the user's J3
  JTAG-header callout: it instead assigns J1 to a keyed 10-pin SWD header and
  J3 to USB-C. Do not copy those designators or the SWD-only allocation over
  the user's programming interface; reconcile J3's actual connector and pin
  numbering from the staged user schematic.
- The C3 connector represents
  an external module interface; module supply decoupling, GPIO2/GPIO8 boot
  straps, UART0 recovery header, antenna/RF layout, and final connector
  selection remain for full HAT integration. Its SWD header footprint and
  exact USB footprint mapping also require review.
- No Rev-D PCB DRC or bench validation exists; the ERC and netlist review do
  not validate capacitor selection, clock startup, reset timing, or any
  deferred USB/radio candidate.

## Earlier C3 coprocessor candidate audit

The details in this section document an earlier candidate investigation, not
a selected Wi-Fi module or authorization to integrate it.

The Rev-C schematic and exported netlist were inspected without modifying
either file. U2 is named `ESP32_C3_mini`, but its footprint and part metadata
identify Seeed SKU `113991054` (XIAO ESP32C3), a development board rather than
a bare ESP32-C3-MINI module. The symbol does not expose the board's EN or USB
signals, so this footprint does not support the required STM32-controlled
reset or a schematic-verifiable USB programming path. A bare module with
exposed EN and strap pins was previously proposed for Rev-D; no module is
currently selected. Any later choice must be reviewed for antenna placement
clear of the HAT's switching power hardware.

### Rev-C U2 netlist findings

| U2 pad | Symbol signal | Current net | Finding |
|---:|---|---|---|
| 16 | 5V | `+5V_reg` | U2 is powered from 5 V through the XIAO board |
| 15 | GND | GND | Common ground |
| 14 | 3.3V | Explicit no-connect | The XIAO's regulated 3.3 V output is not used |
| 9 | GPIO0 | `RXD_ESP` | Connected to STM32 U11 pad 28 (A3) |
| 10 | GPIO1 | `TXD_ESP` | Connected to STM32 U11 pad 27 (A2) |
| 7 | GPIO20 | `CTS_ESP` | Net has no other endpoint; no working CTS connection |
| 8 | GPIO21 | `RTS_ESP` | Net has no other endpoint; no working RTS connection |
| 11, 12, 13, 1-6 | GPIO2-10 | Explicit no-connects | Nine GPIOs are explicitly unused |

Only GPIO0 and GPIO1 have peer connections to the STM32; GPIO20 and GPIO21
have isolated net stubs, and GPIO2-10 are no-connects. In total, 11 of the
13 symbol GPIOs have no functional external peer. The current netlist does
not provide explicit C3 EN or boot control, supply-decoupling evidence for a
bare module, or an implemented C3 programming/recovery path.

### Power and RF requirements

- Supply the bare module from a regulated 3.3 V rail within its 3.0-3.6 V
  operating range. Size the source for at least 500 mA; the module datasheet
  lists 350 mA peak for 802.11b transmit at 20.5 dBm. Include local 10 uF
  bulk and 0.1 uF high-frequency decoupling at the module supply entry, with
  short return paths. Recalculate the shared 3.3 V rail budget; do not assume
  the Rev-C `+5V_reg`/XIAO regulator arrangement transfers to a bare module.
- For ESP32-C3-MINI-1, preserve the datasheet's marked antenna keep-out:
  no copper, traces, or components beneath the antenna region on any layer;
  observe the keep-out in the recommended land-pattern drawing (datasheet
  Figure 11-1), place the antenna at a board edge, and keep nearby metal
  clear. MINI-1U uses an external antenna connector instead of the integrated
  antenna; the antenna is not included and must be placed clear of metal.
  Validate RF performance in the final HAT/enclosure.
- References: [ESP32-C3-MINI-1 datasheet](https://documentation.espressif.com/esp32-c3-mini-1_datasheet_en.html),
  [ESP32-C3 schematic checklist](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/schematic-checklist.html),
  and [Seeed XIAO ESP32C3 documentation](https://wiki.seeedstudio.com/XIAO_ESP32C3_Getting_Started/).

### UART4 link and STM32-owned controls

The following UART4 and reset/boot assignments document an earlier C3
candidate only. Do not configure or route them as an active interface until a
Wi-Fi module is selected and its signal requirements are reviewed:

| Net name | C3 connection | F405 connection | Direction |
|---|---|---|---|
| `C3_UART_RX` | GPIO0, app UART RX | UART4 TX, PC10 | STM32 -> C3 |
| `C3_UART_TX` | GPIO1, app UART TX | UART4 RX, PC11 | C3 -> STM32 |
| `C3_EN_N` | CHIP_EN | PC0, confirmed | Active-low reset/disable, open-drain |
| `C3_BOOT_N` | GPIO9 strap | PC1, confirmed | Active-low download-mode request, open-drain |

Use 3.3 V CMOS levels and common ground; no level shifter is needed when both
devices use the same 3.3 V logic rail. A 115200-baud 8-N-1 link is adequate
for command/telemetry framing. Hardware RTS/CTS is not required for this
traffic; leave C3 UART0 GPIO20/21 available for programming and do not carry
the Rev-C `CTS_ESP`/`RTS_ESP` stubs forward as flow-control signals.

Provide 10 kOhm pull-ups from both `C3_EN_N` and `C3_BOOT_N` to C3 3.3 V.
The module datasheet's peripheral reference circuit recommends a 10 kOhm
CHIP_EN pull-up and 1 uF capacitor to ground; the capacitor value and
population remain gated on verification against the exact orderable MINI-1U
variant and the board's power-up behavior. Keep the CHIP_EN trace short.
Allow the 3.3 V rail to stabilize for at least 50 us before enabling the chip;
hold CHIP_EN low for at least 50 us to reset. These controls are open-drain /
low-side so the F405 cannot back-power an unpowered C3. Default both controls
released so the C3 boots normally.

GPIO2, GPIO8, and GPIO9 are boot strapping pins. Pull GPIO2 and GPIO8 high
for deterministic SPI-flash boot and download-mode entry; keep GPIO9 high by
default. To request ROM download mode, hold GPIO9 low while resetting via
CHIP_EN, then keep the strap stable for at least 3 ms after CHIP_EN rises.
GPIO9 is the `C3_BOOT_N` control; GPIO2 and GPIO8 must not be repurposed
without rechecking boot behavior.

### Programming, recovery, and authority boundary

Use a dedicated 3.3 V UART0 recovery header rather than adding another USB
device path. Expose C3 GPIO21/U0TXD (`C3_PROG_TX`, C3-to-adapter RX),
GPIO20/U0RXD (`C3_PROG_RX`, adapter TX-to-C3), GND, a 3.3 V
target-reference pin, `C3_EN_N`, and `C3_BOOT_N`. Connect an external 3.3 V
USB-UART adapter to the UART signals; the reference pin is not a power input.
The boot and reset controls must remain manually accessible at the header so
recovery does not depend on the STM32 firmware running.

The C3 owns local-network telemetry and, subject to a separately reviewed
security/recovery policy, OTA of its own firmware only. It must never drive
a power-stage, rail-enable, current-limit, or protection signal directly.
All power-control requests pass through the STM32's validated command
handling; safety limits, fault handling, and power-stage state remain
STM32-owned. C3 OTA must not write or alter STM32 firmware/configuration or
safety limits. Loss of C3, Wi-Fi, or an update must not interrupt
deterministic STM32 control.

## Work sequence and review gates

1. **Gate 1 source reconciliation completed (2026-10-09):** the current
   Rev-C HAT schematic and its fresh KiCad netlist export are the source for
   HAT connector/control routing. The export matches the committed `.net`
   electrically; the HAT PCB is not reconciled and is not an approved copy
   source for its PCB-only circuitry. `docs/STM32_BLUEPILL_PIN_TABLE.md`
   records the confirmed, conflicting, and unknown Rev-D reuse blocks,
   including the separate Regulator Rev-C source applicable to the power
   stage. Do not copy the old AW9523/Q3/Q9/Q12 screenshot mapping into Rev-D.
   These are committed-source findings, not a physical-board correlation
   claim. The user direction below supersedes the prior blanket bench
   prerequisite for circuit reuse; keep source and connectivity
   uncertainties visible while integrating.
2. The F405 control-pin allocation, reset-safe bias targets, clock target, and
   boot straps are documented here with citations. USB/C3 details are earlier
   candidates only: native USB is deferred and no Wi-Fi module is selected.
   The user's schematic interpretation must be reviewed before any KiCad
   integration.
3. **Session 4 completed (2026-10-09):** created
   `hardware/kicad/dsp-regulator-hat-rev-d/` with a root project and separate
   hierarchical `MCU.kicad_sch`. Rev-C source files and PCB were left
   untouched; no Rev-C board content was copied.
4. **Session 4 review completed:** exported the netlist to the project's
   gitignored `build_kicad/` directory, accounted for all 64 F405 pins, and
   checked power/support pins, earlier C3/USB candidate connections, and SWD.
   KiCad 10.0.5 ERC reported 0 errors and 0 warnings. This support-sheet
   review does not select those interfaces or supersede the current scope.
5. **Editable starter created (2026-10-09):** the separate
   `hardware/kicad/dsp-regulator-hat-rev-d-full/` project copies the reviewed
   root, setup and local MCU sheet under full-HAT project names. No reused
   HAT circuitry, bare C3 module, antenna, or PCB has been added.
6. **Historical first integration pass (2026-10-09):** the PR112 work
   initially imported the repository Rev-C schematic. That pass was later
   superseded when the user selected the exact 2026-09-21 supplied schematic;
   its source and 0/80 ERC figures below are historical, not current.
7. **Corrected source selection and HAT rebuild (2026-10-10):** rebuild only
   the full project's HAT sheet from the user's exact selected file, preserve
   the local MCU/root and external projects, and map only supported source
   interfaces. Current evidence is in the latest-pass section below.
8. Full-HAT integration, PCB DRC, and bench validation remain separate
   fabrication-release gates. ERC alone cannot validate capacitor
   requirements, USB clock accuracy, reset safety, signal integrity, or
   pin-multiplexing assumptions.

The controller choice and cited F405 allocation/support targets are settled.
The session-4 support sheet has passed an initial ERC/netlist review, but it is
**not routed or electrically released**. USB timing/ESD review, part
qualification, full-HAT integration, PCB DRC, and bench validation remain
open.

### Session 4 schematic review (2026-10-09)

Project: `hardware/kicad/dsp-regulator-hat-rev-d/`
(`DSP-Regulator-HAT-RevD-Support.kicad_sch` with child `MCU.kicad_sch`).
The machine-readable ERC report and exported netlist are in the gitignored
project `build_kicad/` directory. KiCad CLI version: 10.0.5. ERC result:
**0 errors, 0 warnings**.

Netlist review confirmed:

- All 64 STM32F405RG LQFP64 pins are accounted for. VDD pins 19/32/48/64 and
  VBAT pin 1 map to `+3V3`; VSS pins 18/63 and VSSA pin 12 map to GND;
  VDDA pin 13 is supplied through the 0 Ω link and has local bypass; VCAP_1
  pin 31 and VCAP_2 pin 47 each connect only to their own 2.2 µF capacitor.
- The four digital VDD pins have one 100 nF bypass each and a local 4.7 µF
  rail capacitor. NRST pin 7 has its 10 kΩ pull-up, 100 nF capacitor, reset
  switch, and SWD-header connection. BOOT0 pin 60 and PB2/BOOT1 pin 28 each
  have a 10 kΩ pull-down; the BOOT0 recovery jumper raises BOOT0 from 3.3 V.
- HSE PH0/PH1 (pins 5/6) connect to the crystal and separate ground-referenced
  load-capacitor nets. Their fields retain the candidate/unverified status
  described below.
- PC10/pin 51 is `C3_UART_RX` (F405 UART4 TX to C3 GPIO0/RX), and PC11/pin 52
  is `C3_UART_TX` (C3 GPIO1/TX to F405 UART4 RX). PC0/pin 8 is `C3_EN_N`;
  PC1/pin 9 is `C3_BOOT_N`. Both controls have 10 kΩ pull-ups to 3.3 V and
  terminate at the external C3 interface connector.
- USB PA11/pin 44 maps to D− and PA12/pin 45 to D+ through U2, whose Value is
  `USBLC6-2SC6`. Type-C connector D+/D− pins A/B are paired correctly, both
  CC pins have 5.1 kΩ Rd resistors, and the connector shield/common ground
  is tied to GND. Connector VBUS reaches PA9/pin 42 only through R9 (4.7 kΩ)
  and R10 (10 kΩ to GND); VBUS is not on a HAT power rail. PA10/USB ID and
  SBU1/SBU2 are explicitly unconnected.
- PA13/pin 46 and PA14/pin 49 map to SWDIO and SWCLK. The keyed 10-pin SWD
  header also exposes target 3.3 V reference, GND, and NRST; SWO is
  unconnected, and the debugger reference is not a target-power input.
- Unallocated F405 GPIOs are explicitly marked no-connect in this minimum
  support project; this does not reserve or remove their frozen Rev-D
  assignments from the full-HAT design.

Review findings and qualification status:

- The 8.000 MHz crystal and two 10 pF C0G/NP0 load capacitors are marked
  `candidate; UNVERIFIED` in their schematic Value fields. The two capacitors
  are DNP pending selection of the crystal, load calculation including board
  parasitics, and oscillator-startup review.
- The optional 1 µF C3 CHIP_EN capacitor is marked
  `candidate; UNVERIFIED` and DNP. Confirm its fit/value against the exact
  ESP32-C3-MINI-1U ordering code and 3.3 V rail ramp before populating it.
- J4 is an interface connector, not the C3 module symbol. C3 local supply
  bypassing, GPIO2/GPIO8 strap pulls, UART0 recovery, module/antenna choice,
  RF keep-out, and antenna validation are not implemented by this support
  sheet.
- Exact SWD connector/footprint selection and validation of the USB4105
  footprint against the orderable GCT variant remain open. No PCB, DRC, USB
  powered/unpowered insertion test, crystal startup test, or bench test was
  performed. Review ESD placement and 90 Ω USB routing during layout.

### User-approved integration direction (2026-10-09)

- Prior HAT circuits are working reuse candidates and may be replaced as
  needed. A full Rev-C bench requalification is not required before Rev-D
  integration. The fan is untested; its later bench check is nonblocking.
- Earlier direction proposed replacing the old ESP32-C3 development board
  with a bare ESP32-C3-MINI-1U. The 2026-10-13 user direction supersedes that
  module choice: Wi-Fi is likely, but no module/interface is selected.
- The supplied 2026-08-28 production Rev-C PCB/Gerber/drill set is the working
  manufacturing reference. Exact physical-board and schematic correlation
  remain unresolved; neither manufacturing outputs nor the committed
  schematic prove a match. Do not copy or modify external OneDrive
  production files. PR #111 records the mismatch but is not merged at this
  starter's creation; this direction does not depend on that PR being merged.
- Record selected sources, changed/replaced blocks and pin/net/safe-state
  reviews in the full-HAT project. Integration may proceed without a blanket
  Rev-C bench gate; Rev-D electrical, layout, fabrication and bench gates
  remain required. Do not treat the separate Regulator #62 namespace as
  proof of HAT connectivity.

### Independent full-HAT starter review (2026-10-09)

Project: `hardware/kicad/dsp-regulator-hat-rev-d-full/`
(`DSP-Regulator-HAT-RevD-Full.kicad_pro`,
`DSP-Regulator-HAT-RevD-Full.kicad_sch`, local `MCU.kicad_sch`).
The root title identifies it as an integration starter. All project-instance
names, including the MCU's 34 symbol instances, use the new project name;
UUIDs, sheet paths, annotation and circuitry are preserved. No child sheet
is shared with the support-only project.

KiCad CLI **10.0.5 ERC: 0 errors, 0 warnings** for the copied support
schematic only. Both root and `/MCU/` hierarchy load in the exported netlist;
comparison to a fresh support-project export found identical components,
symbol-library data and pin/net topology: **31 components, 68 nets, all
64 F405 pins accounted for**. Candidate/DNP markings and unallocated GPIO
no-connects are unchanged. SHA-256 before/after checks confirmed all four
original support-project files and all five HAT Rev-C files byte-identical.
Reports and comparison exports are in the starter's gitignored
`build_kicad/` directory.

At starter creation: F405 support, Type-C/USB and logical C3 interface.
Absent at that point: full-HAT
reuse/integration circuits, bare C3 module and antenna implementation, and
PCB. This review is **not full-HAT ERC, PCB DRC, fabrication or bench
validation**. Crystal/load, EN timing, module/antenna, connector footprints,
power budget, safe states, USB/ESD/RF layout and Rev-D hardware validation
remain open. The subsequent HAT-sheet rebuild is documented below; preserve
the reviewed support project unchanged.

### Superseded PR112 integration pass (2026-10-09; historical)

PR112's initial full-project HAT import used the repository Rev-C schematic
(64 components / 105 nets) and reported 102 full-project components, 128
nets, and 0 ERC errors / 80 warnings. The user subsequently selected the
exact 2026-09-21 supplied schematic as the Rev-D HAT baseline. That earlier
source choice, ISET mapping, R64 change, interface list and ERC/netlist
figures are superseded; they are not current design or validation claims.

### Corrected selected-source HAT integration (2026-10-10)

The user-selected file is
`C:\Users\forch\OneDrive\JLCPCB files\Development station supply\Regulator Hat\REV C\KiCad Files\DSP-Regulator-HAT-RevC.kicad_sch`
(SHA-256
`34EB41BA12237268CF8E8C640CFA2B76A4710CFF8DE99C9E988C9717D22872B3`).
Its fresh KiCad CLI 10.0.5 export has 57 components / 83 nets. The HAT sheet
retains 55 source components after removing source U11 (Blue Pill) and U2
(ESP32-C3 development board). R1/R2/R3 were renamed R20/R21/R22 solely to
avoid collisions with the unchanged MCU sheet; retained values and footprints
match the selected source.

Only source-supported interfaces were joined to inspected F405 globals:
SPI flash (`SPI_SCK`, `SPI_MISO`, `SPI_MOSI`, `Memory_CS`), CH340 UART
(`UART1_TX/RX`), UDI (`DISP_UART_TX/RX`), I2C (`I²C SCL_0/SDA_0`), fan
control (`FAN_PWM`) and SWD data/clock (`SWDIO/SWCLK`). Global-label
normalization and the `+3.3V Boot` to `+3V3` rail join preserve all retained
source pin-pair connectivity. The WS2812B D12 DIN is the one intentional
source-pin exception: it is tied to GND rather than connected to F405 PC13.
Unused CH340 CTS/RTS are marked NC because the frozen F405 contract provides
TX/RX only.

The selected source's J12 contract remains unchanged: pins 1/5/6 GND, pin 2
`+5V_Boot`, pin 3 `+3.3V Boot` (joined to the MCU `+3V3` domain), and pin 4
`+12V`. It has no ISET destinations, shift-register or AW9523. No such
endpoints were invented or imported. The fan path is retained with its source
3-pin J7, D11/JP1 supply selection between `+5V_Boot` and `+12V`, Q9
switching, R64 at 100 kΩ and tach pull-up R3 (renamed R22, 10 kΩ). No fan
polarity, supply, connector or value was changed to match the other source
copy or frozen bias target; fan validation remains open. J4 remains a logical
external C3 interface only; no bare module, power/strap/recovery or antenna
implementation is present.

Validation: the three-sheet project exports **95 components / 107 nets**.
All 55 retained-source values/footprints and 1,056 source component pin-pairs
were compared; no pair was lost or added beyond grounding D12 DIN. The root
and local MCU sheet are byte-identical to their pre-change copies, references
are unique, and the netlist resolves pages 1/2/3. KiCad CLI 10.0.5 full-
severity ERC reports **0 errors / 64 warnings** (28 footprint-library, 28
symbol-library, 3 symbol/library mismatch, 5 isolated-pin-label). No ERC
exclusions were added. The support-only project, repository Rev-C projects
and external production folder were hash-checked unchanged. This remains
partial design integration—not PCB DRC, fabrication, physical-board
correlation, safe-state acceptance or bench validation.

## Session breakdown

Each session uses its own branch and PR. Each session also has a reusable
VS Code Copilot Chat prompt in `.github/prompts/` (run `/<prompt-name>` in
chat). The same text can serve as a Copilot app session kickoff. Every session
updates this document with its evidence and remaining gates, and leaves the
Rev-C KiCad files unchanged.

| # | Branch | Prompt | Scope | Depends on |
|---|---|---|---|---|
| 1 | `hw/revc-source-reconcile` | `revd-1-revc-source-reconcile` | Reconcile the Rev-C schematic and netlist, including the #62 Q9/Q3/Q12/U4 conflicts | — |
| 2 | `phil-cia-f405-pin-freeze` | `revd-2-f405-pin-freeze` | Freeze cited F405 control pins, reset-safe states, clock, boot, and candidate USB support values | C3/USB choices are now unselected/deferred by 2026-10-13 user direction |
| 3 | `hw/revd-c3-coprocessor` | `revd-3-c3-coprocessor` | Earlier C3-MINI-1U candidate audit; module/interface is not selected | Superseded as a selection by 2026-10-13 user direction |
| 4 | `hw/revd-f405-support-sheet` | `revd-4-f405-support-sheet` | Separate Rev-D KiCad project, MCU support sheet, ERC and netlist review | 2, 3 |
| 5 | `hw/revd-hat-integration` | `revd-5-hat-integration` | Integrate in the separate full-HAT starter; full ERC, then layout/DRC release gates | Reviewed session-4 input and independent starter; source findings/user direction above, no blanket Rev-C bench prerequisite |
| 6 | `firmware/f405-target` | `revd-6-f405-firmware-target` | F405 PlatformIO target using the frozen pin map | 2 |

Sessions 1–3 can run in parallel. Rev-C bring-up continues independently.
VS Code tasks `Rev-C: KiCad ERC` and `Rev-C: Export netlist` write their
reports to the gitignored `build_kicad/` directory.

## References

- [ST DS8626, STM32F405/407 datasheet](https://www.st.com/resource/en/datasheet/stm32f405rg.pdf)
- [ST AN4488, STM32F4 hardware development](https://www.st.com/resource/en/application_note/dm00115714.pdf)
- [ST RM0090, STM32F405/407 reference manual](https://www.st.com/resource/en/reference_manual/dm00031020.pdf)
- [ST AN4879, USB hardware and PCB guidelines](https://www.st.com/resource/en/application_note/dm00296349-usb-hardware-and-pcb-guidelines-using-stm32-mcus-stmicroelectronics.pdf)
- [Rev-C signal contract](STM32_BLUEPILL_PIN_TABLE.md)
- [UDI contract](DISPLAY_INTERFACE_STANDARD.md)

The installed KiCad symbol verifies pad numbering only, not the legality of
alternate functions or the adequacy of board support circuits.
