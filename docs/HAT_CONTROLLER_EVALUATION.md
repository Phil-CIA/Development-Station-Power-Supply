# HAT Controller Decision and Rev-D Migration (#102)

**Status:** Hardware-first Rev-D planning: produce a buildable HAT PCB with
bare STM32F405RG and the selected Seeed XIAO ESP32C3 development board
(SKU 113991054). The working schematic set is not yet reconciled; no PCB
or fabrication approval is established. Use the rebased plan below before
continuing schematic edits. Rev-C work remains separate.

This decision applies to the future HAT revision, referred to here as
Rev-D. Continue Rev-C bring-up and firmware work separately.

## Rev-D F405 HAT PCB Plan (rebased 2026-10-14)

### Current user direction: recover original, then user edits

This direction supersedes the earlier hierarchical-source selection and
agent consolidation/corrective assignments.

- The user owns schematic capture and layout of the drawing. Agents provide
  bounded change instructions and read-only visual/electrical review; they
  must not reconstruct, flatten, rearrange, or edit the schematic without
  fresh explicit authorization.
- The authoritative working destination is
  `C:\Users\user\Esp32 projects VScode\Development-Station-Power-Supply\hardware\kicad\dsp-regulator-hat-rev-d-full\DSP-Regulator-HAT-Rev_D_My_Edits.kicad_sch`.
  The required baseline is the user's original combined, readable drawing,
  not an automatically reconstructed replacement or an assumed Git version.
- The user explicitly supplied the original recovery source:
  `C:\Users\user\OneDrive\Junk - Temp cloud folder to exchange files\DSP-Regulator-HAT-Rev_D_My_Edits.kicad_sch`.
  Its existence was checked (2,129,510 bytes). Restoration to the working
  destination is not yet verified. Preserve the current destination before
  copying this source byte-for-byte; leave the supplied original untouched.
  Do not substitute commit `b3f2207` or continue searching history for a
  different baseline.
- Restore only an identified original to that exact destination, preserving
  recovery copies outside the active design set. Do not delete more files or
  import the app worktree's edits.
- Once the user recognizes the original drawing, give one circuit-level
  edit package at a time. Preserve its existing arrangement. Review the
  user's saved changes visually and electrically before the next package.
- The final design remains one flat schematic, without child sheets.
  Prior connectivity and ERC reports do not establish recovery of the
  original drawing.

This resumes the hardware-first plan from the "Rev d f405 evaluation"
conversation and incorporates this chat's XIAO selection and target
corrections. This is a planning-baseline update, not a Git rebase or approval
to merge the competing schematic implementations.

### Confirmed direction and current evidence

- The deliverable is a populated, bring-up-ready F405 HAT PCB. Firmware
  migration supports that deliverable; a successful firmware build is not
  a substitute for schematic, layout, or board validation.
- Review the F103/Blue Pill conversion signal by signal and account for
  all 64 F405 LQFP64 pads, including power and unused pads.
- Preserve the original conversation's full JTAG plus SWD intent for J3.
  The current pin contract still says SWD-only; reconcile that conflict
  before freezing pins or capturing the debug header. Connector designators
  from the support project do not establish the user's J3/J4/S1 meanings.
- The XIAO board replaces the earlier bare C3-MINI recommendation. Its
  approved interface is recorded under "Selected Rev-D architecture" below;
  its onboard regulator, USB-C, reset, and boot controls remain board-local.
- The supplied `DSP-Regulator-HAT-Rev_D_My_Edits.kicad_sch` was retrieved
  from commit `b3f22074d24b5c92be30aad0e59c2b4612f1cba8` on
  `hardware/dsp-regulator-my-edits-copy`. Before the local XIAO addition it
  was a HAT-only sheet with no placed F405 or C3 controller. Cached library
  symbols are not placed controller instances.
- Local, uncommitted XIAO additions now exist in both that copy and
  `MCU.kicad_sch`, with J4 in both. The project root still selects
  `HAT.kicad_sch` and `MCU.kicad_sch`, not the user's named copy. These are
  alternatives to reconcile, not a ready-to-combine schematic set.
- The original conversation reported a preliminary
  `docs/F405_PAD_LEDGER.md`; that file is absent from this worktree. Recover
  or reconstruct it and reconcile it with the selected schematic, rather
  than treating the prior conversation's ledger as verified here.

### Ordered work packages and review gates

| Gate | Work package | Required exit evidence |
|---|---|---|
| 1. Recover the original drawing | Preserve the current file, identify the user's pre-agent combined drawing, and recover it to the exact destination above. Record provenance and hash; leave unrelated designs untouched. | User recognizes the recovered drawing visually. One flat authoritative schematic; user owns edits, agents review. |
| 2. Read-only migration review | Recover/rebuild the 64-pad ledger. Trace every retained F103 signal to its circuit destination and proposed F405 pad/AF. Review the actual J3/J4 and related headers, Y1, and S1. Include ISET, fault/protection, shift-register/AW9523, SPI flash, CH340, UDI, I2C, fan and USB paths; record missing endpoints instead of inventing them. | Every F405 pad accounted for; endpoint/polarity and peripheral conflicts documented. Resolve full JTAG versus SWD-only. Produce a bounded, source-specific schematic change list for approval. |
| 3. Bare-MCU and XIAO support review | Confirm all power pins, VCAP, analog/backup supplies, bypassing, reset/boot/recovery and debug. Select the HSE crystal and calculate its loads from the actual part/layout assumptions; do not freeze Y1 from an unverified example. Review XIAO supply budget, UART, antenna placement and USB/button access, including simultaneous USB/external power and unpowered-interface behavior. | Selected parts/footprints and support circuits backed by local references; power and recovery paths reviewed; no assumption that Blue Pill onboard support transfers to bare silicon. |
| 4. Schematic capture and freeze | The user applies reviewed circuit-level changes to the original drawing, one package at a time. Agents audit the saved drawing and connectivity without rearranging it. Update the pin contract to match reviewed hardware decisions. | Visual review and KiCad netlist prove the intended circuit and pad/net mapping; ERC findings are reviewed against a fresh baseline; unresolved safety-critical paths block schematic freeze. |
| 5. PCB implementation | Confirm mechanical envelope, mounting and mating connectors, then place and route. Prioritize MCU decoupling/VCAP, HSE, protection/sense returns, USB, XIAO antenna clearance and programming access. | Footprints/pin 1 and connector orientation reviewed; stackup/routing constraints recorded; final DRC and connectivity reviewed, with no unexplained unconnected items. |
| 6. Fabrication release | Review BOM/availability, assembly orientation, test points and manufacturing outputs against the frozen design. | Explicit release approval of schematic, PCB, BOM and fabrication/assembly package; no ERC/DRC result from another revision used as release evidence. |
| 7. Prototype bring-up | Inspect assembly; power up with current limiting; verify rails, reset/boot, SWD/JTAG, clock and safe inactive outputs before exercising peripherals. Then verify protection, control paths, UDI/CH340, flash/I2C/fan, native USB and XIAO coexistence as applicable. | Recorded measurements and programming/recovery results on the actual Rev-D board. Only then expand firmware and network/OTA qualification. |

**Immediate next gate:** Recover and visually confirm the user's original
drawing, then guide the user's edits one circuit at a time.
Do not start routing or make further agent schematic edits. Recommendations for crystal parts, PCB reuse,
or circuit changes are not confirmed decisions until their review gate.

Existing ERC/netlist figures elsewhere in this document and the pin contract
refer to earlier project snapshots, not the current alternative HAT copy.
The installed KiCad CLI is 9.0.5 and failed to load the current KiCad 10-format
file; a compatible KiCad toolchain must establish new netlist/ERC evidence
before Gate 4 can pass. Structural text checks alone do not establish
electrical or graphical correctness.

## Confirmed future requirements

| Function | Current direction | Boundary |
|---|---|---|
| PC display link | USB device with CDC serial telemetry; a separate PC application renders a larger dashboard | Data/telemetry path, not USB host functionality. The existing CH340C/USART debug path is distinct from the future native USB interface. |
| Wi-Fi | Local-network telemetry and OTA updates | No remote power control has been requested. OTA security, recovery, and update interruption behavior must be evaluated before selection. |
| Power control | Preserve a deterministic, safe control path | USB, Wi-Fi, and update activity must not compromise safe output states, hardware protection, or fault reporting. |

These are future-revision requirements, not authorization to enable Wi-Fi,
OTA, or a new USB path on Rev-C. The exact PC telemetry schema, update
security/recovery policy, and network provisioning behavior remain open.

## Selected Rev-D architecture

The selected architecture is:

- **STM32F405RG** as the on-board, bare LQFP64 control MCU. It replaces the
  STM32F103C8T6 Blue Pill development board used by the current firmware
  bring-up setup and remains the deterministic real-time/control and safety
  authority.
- **Seeed XIAO ESP32C3 (113991054)** as the separate Wi-Fi coprocessor, using
  its onboard USB-C, reset/boot controls, and regulator. The board is powered
  from the selected HAT source's `+5V_Boot` rail; its 3V3 output is unused.
- **USB CDC device telemetry** from the HAT to a PC, where a separate
  application can render the larger dashboard.
- Keep Wi-Fi/network activity from directly owning time-critical rail control
  or bypassing STM32 safety/fault handling.

The STM32F405RG selection is final for this architecture decision. The cited
F405 allocation and minimum-support targets are in the
[Rev-D pin and support contract](HAT_REVD_PIN_AND_SUPPORT_CONTRACT.md).
The XIAO UART mapping is F405 PC10/UART4 TX to D7/GPIO20/U0RXD and XIAO
D6/GPIO21/U0TXD to PC11/UART4 RX. PC0/PC1 are no longer C3 control pins and are left
unconnected. The old bare-module plan and its STM32-managed EN/BOOT controls
are superseded. Confirm the XIAO board revision, `+5V_Boot` current budget,
module clearance, and USB/reset/boot accessibility during layout; no Wi-Fi or
OTA firmware behavior is part of this hardware pass.

The STM32F405RG is an LQFP64 device, not a Blue Pill module. Rev-D must
provide the MCU's required board-level power, clock/reset/boot, programming,
and debug support. The existing Blue Pill is the current Rev-C bring-up
controller and is not the Rev-D implementation.

## Rev-C work continues in parallel

Continue Rev-C firmware development, integration, and bench work wherever
possible while Rev-D migration proceeds. Issue #102 is not a
hold on the current revision and does not replace its remaining firmware and
validation work. Keep changes compatible with Rev-C hardware; when a feature
cannot reasonably fit or operate on the current controller, record that
constraint and defer only that feature or implementation to the future
revision rather than stopping unrelated Rev-C progress.

## Existing controller baseline

| Item | Current evidence |
|---|---|
| Controller | STM32F103C8T6 Blue Pill, 72 MHz; guaranteed 64 KiB program flash and 20 KiB SRAM |
| Firmware links | USART1 to CH340 debug, USART3 to UDI display, I2C on PB8/PB9, SPI external flash, AW9523 interrupt on PB7; see `docs/STM32_BLUEPILL_PIN_TABLE.md` |
| External memory | W25Q128 is SPI data flash for tests/configuration; it is not executable MCU flash or working SRAM |
| Flash constraint | The Rev-C firmware build exceeds the F103C8's 65,536-byte program-flash capacity, and more features remain to be developed. This is sufficient to rule out the F103C8 for the complete planned firmware; the small variation between reported build sizes does not change that decision. |

The remaining Rev-C firmware and validation work is tracked in
`docs/FIRMWARE_DEVELOPMENT_PLAN.md`. Size the F405 firmware for that remaining
work and additional planned features, with an explicit growth reserve; do not
infer the full requirement from the present build alone.

## Migration and implementation checklist

The [Rev-D pin and minimum-support contract](HAT_REVD_PIN_AND_SUPPORT_CONTRACT.md)
provides the frozen, cited F405 allocation and schematic review gates.
Confirmed interface decisions: supply-powered USB device (data/VBUS sensing
only) and a dedicated UART between the STM32 and C3. The XIAO development
board (SKU 113991054) is the selected coprocessor; its D6/D7 UART mapping,
5V/GND connection and unused 3V3 output are represented in the separate
editable full-HAT project. PC0/PC1 are unconnected. The reviewed support-only
schematic remains the pre-XIAO design. The full project retains the corrected,
partial source-backed HAT integration; its updated netlist and ERC results
are recorded in the full-HAT README. The earlier support-only 0/0 result and
superseded PR112 repo-source 0/80 result are not current full-HAT ERC claims.
Source-supported SPI flash,
CH340, UDI, I2C, fan-control and SWD data/clock paths are mapped; ISET
destinations, shift-register/AW9523 circuits and PCB remain unintegrated. Under the user's
2026-10-09 direction, prior HAT circuits are reuse candidates; full Rev-C
bench requalification and the untested fan's later bench check do not block
integration. The selected schematic is not proven to match the production
PCB or any physical board, and Rev-D validation remains open; see the contract
for the source boundary and remaining gates.

The F405RG provides up to 1 MiB of flash, 192 KiB SRAM, and USB OTG FS
according to ST documentation. Confirm the exact datasheet limits and memory
regions during firmware migration. The ESP32-C3 remains a separate radio
coprocessor; do not merge its networking responsibilities into the STM32
control loop.

- [ST STM32F405RG product page](https://www.st.com/en/microcontrollers-microprocessors/stm32f405rg.html)
- [ST STM32F405RG datasheet](https://www.st.com/resource/en/datasheet/stm32f405rg.pdf)
- [Espressif ESP32-C3-MINI-1 datasheet](https://documentation.espressif.com/esp32-c3-mini-1_datasheet_en.html)

1. **Board-level STM32 integration:** replace the Blue Pill module representation
   with the exact STM32F405RG LQFP64 symbol and footprint; allocate VDD/VSS,
   VDDA/VSSA, VCAP, decoupling, reset, boot-strapping, clock source, and SWD
   programming/debug access from the current ST documentation and design
   requirements.
2. **Pin/peripheral migration:** map every current F103 signal contract to
   legal F405RG LQFP64 pins and alternate functions. Preserve USART for CH340
   debug and UDI, I2C, SPI W25Q128, shift-register controls, AW9523 interrupt,
   and needed timers/PWM/ADC. Check all simultaneous peripheral use and avoid
   assuming pin-name equivalence between MCUs.
3. **USB CDC hardware:** reserve and route the F405 USB OTG FS device D+/D-
   signals with the required connector, protection, VBUS sensing/power
   policy, and routing constraints. Confirm USB CDC does not conflict with
   existing debug/programming paths.
4. **C3 coprocessor interface:** integrate the Seeed XIAO ESP32C3 board with
   the approved UART4-to-D6/D7 mapping and `+5V_Boot` input. Verify current
   budget, module clearance, and access to board-local USB-C/reset/boot
   controls during layout. Define the STM32-C3 transport and behavior when
   Wi-Fi is absent or the coprocessor resets before enabling firmware use.
5. **Firmware migration:** add a dedicated STM32F405RG build target and move
   the controller firmware off the F103C8 memory map. Revalidate startup,
   safe output defaults, fault latency, watchdog behavior, calibration and
   persistence, UDI, USB CDC telemetry, and build-size/RAM headroom.
6. **Network/update boundary:** define provisioning and local telemetry,
   OTA authentication/signing, rollback/recovery, and power-loss behavior.
   OTA may update the C3 firmware; any STM32 update path must be designed and
   independently validated. Remote power control remains out of scope.
7. **Hardware verification:** run schematic ERC, pin/net contract checks,
   footprint review, PCB DRC, and programming/boot/USB/Wi-Fi coexistence
   tests. Keep fabrication release gated on the applicable Rev-D electrical
   and safety review.

The W25Q128 remains external SPI data flash. It may support data storage or
update staging only if a future boot/update design explicitly implements and
validates that role; it does not replace the F405's executable flash or RAM.
