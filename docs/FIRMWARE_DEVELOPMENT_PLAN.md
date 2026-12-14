# Firmware Development Plan

Status: active. This is the feature inventory and branch plan for firmware
work going forward, replacing "figure it out from old handoff docs" with a
single tracked list. Follow `docs/SYSTEM_DEVELOPMENT_WORKFLOW.md` for how to
branch, PR, and merge each item below.

## Immediate execution priority (2026-12-12)

The STM32F405 (`f405rg`) is the only active controller target. F103/Blue Pill
profiles remain legacy reference configurations, not targets for new
implementation, planning, or validation.

The per-channel output controls and CrowPanel dashboard work are complete for
this round: PR #141 implemented the controls, the operator accepted Parts G/H
on 2026-12-11, and PR #142 recorded that acceptance and its evidence gaps.
PR #143 corrected the unsupported CV status bits; issue #77 is closed for now.
Do not restart the completed Part G/H work or infer that current-limit
regulation or hardware OCP was validated. See the README "Now / Next / Parked"
block and the CrowPanel tracker.

The next active work is the remaining Rev-D implementation and release gates
tracked under #126. The operator reports the PCB has been ordered and the
SuperMini footprint is complete; remaining gates are still open. Any physical
bench work must be selected separately and is not requested by this roadmap.
Superseded F103/Rev-C bucket-evidence issues (#56, #58–#60) are closed.

Per-channel output contract as implemented (bench steps in
`docs/REVD_FIRST_LIGHT_RUNSHEET.md`):

- CH1 = AW P0.1 high path (Q2/Q8) with P0.2 low path (Q1/Q7) held off; CH2 =
  P0.3 high path (Q5/Q11) with P0.4 low path (Q4/Q10) held off. This follows
  the 2026-10-07 bench evidence, where terminal output followed `Q2ON` /
  `Q5ON` / `Q4ON` with Q3/Q9 low. It corrects the earlier "CH2 = P0.5 → Q9"
  note below: P0.0/P0.5 (Q3/Q9) are buck ON/OFF controls and are not used.
- ON requires a fresh, readable, clear AW fault sample; writes are verified by
  readback; failures report `UNKNOWN`, never `OFF`; boot is always OFF.
- `OUTPUT` no longer drives or persists D9 (heartbeat indicator only).

### Issue #125 — existing HAT LED policy (implementation in progress)

- F405 PB12 drives D12 (CH1) and D13 (CH2) in the ordered Rev-D WS2812B chain.
- Each pixel shows the last confirmed channel command state: green ON, blue
  OFF, amber when the channel or AW9523 fault sample is unknown, and red when
  the sampled shared fault input is active (fault takes precedence).
- Brightness is capped at 16/255. Pixels are transmitted only after a color
  change; no pattern delay or repeated animation is used.
- Colors describe command/write-readback state, not measured terminal voltage
  or a guarantee that the output is fault-free. The AW9523 fault input is
  sampled on interrupt and polled once per second; a sample older than 1500 ms
  is unknown/amber. A silent/stuck fault path beyond that observation model and
  MCU halt cannot be detected by these pixels. The firmware cannot update them
  in reset or bootloader mode.
- Regulator-board D15 (AW9523 P1.0, also called D9) gives an 80 ms pulse after
  each successful once-per-second AW9523 fault sample. It indicates recent
  regulator I2C communication only; it is not an output or fault indicator.
  The pulse uses timed state transitions, and failed OFF writes are retried.
  F405 `D9ON`/`D9OFF` manual controls are disabled; F103 legacy behavior stays.
- Passive rail-presence LEDs, Wi-Fi behavior, and the unverified SuperMini
  GPIO8 LED path are unchanged. On 2026-12-14, the F405 image was flashed and
  verified over ST-Link after a full 1 MiB internal-flash backup. Boot and
  readback confirmed both channel outputs OFF (`p0=0x00`, `c0=0xC0`); the
  AW9523 boot setup and live fault sample passed. The operator visually
  observed regulator-board D15 flash briefly about once per second. No output
  rails were switched. Only the SuperMini onboard Wi-Fi LED indications remain
  untested; #125 acceptance is pending that check. D15 is the regulator
  AW9523 communication heartbeat, not a Wi-Fi indicator.

### Historical priority record (2026-12-08; superseded)

The user reports the assembled Rev-D F405/SuperMini HAT matches the `My_Edits`
PCB preserved by #130. Limited isolated tests are recorded in the initial
bench record below, including ST-Link, LED, native USB CDC, local I2C, and a
CrowPanel diagnostic UART round trip. PR #135 aligns the main `f405rg` startup
pin map and records its limited startup bench check below. This does not
validate telemetry, independent rail control, protection, or
electrical/fabrication readiness. Keep remaining implementation and bench
gates under issue #126.

The startup/pin-alignment step is complete (#135, squash-merged as `0da90f1`).
At the time, the next firmware stage was truthful telemetry. Subsequent work
completed per-channel OUTPUT controls (#141), recorded CrowPanel operator
acceptance (#142), and cleared the unsupported CV status bits (#143). Current
priority is the remaining Rev-D gates under #126, not F103 profile work.
The F103 compact and full-bench profiles remain legacy reference configurations.

The existing `f405rg` PlatformIO environment sets
`STM32_ENABLE_BRINGUP_BENCH_COMMANDS=1`, so the F405 build includes the
full-bench command set. No rollback of the compact F103 profile is needed to
restore those commands. This does not establish full F405 hardware
compatibility. The user's `My_Edits` design is preserved, selected startup pin
ownership is aligned, and limited application startup observations are
recorded below. Continue reconciling remaining firmware behavior and
re-checking intended features on hardware. Track the remaining implementation
and validation gates under issue #126.

### Issue #126 gate ledger (2026-12-12)

Evidence classes: **C** = committed source/build or a reproducible tool run,
**O** = operator report, **B** = recorded bench evidence in this document.
Scope decision (2026-12-12): #126 closes for this round once the source,
pin-ownership, desk-review, DRC and budget items are done; the custom UART4
loader, C3 firmware/network and Rev-D bench qualification move to new issues,
and Rev-E findings go to #95. No gate is upgraded by this ledger alone.

| # | Gate | Status | Evidence / remaining gap |
|---|---|---|---|
| 1 | Preserve source; reconcile docs | Done (this round) | C: My_Edits `.kicad_sch/.kicad_pro/.kicad_pcb` committed (#130); git blobs match the recorded SHA-256. Rev-D README now leads with My_Edits as authority; pin contract carries the as-built map. |
| 2 | SuperMini symbol → footprint → PCB, mechanical | Done (#147) | C: footprint committed and used by U2 in the PCB. O: footprint complete, PCB ordered, board assembled and matches the PCB. B (#147, 2026-12-12): operator reports hole fit, envelope, height and antenna clearance OK; C3 operated over its USB and UART4 only (gate 6), no radio use on record. |
| 3 | Electrical qualification | Desk review and #147 bench done; #152 clock recovery passed on repeat, anomaly unresolved | C: [desk review](../hardware/kicad/dsp-regulator-hat-rev-d-full/README.md#electrical-desk-review-from-the-my_edits-netlist) (crystal/load, VCAP, decoupling, reset/boot, USB-C Rd/ESD/VBUS isolation, PA9 divider, C3 signals). B: `+3.3V Boot` 3.28 V; USB CDC enumerates; WS2812B works without a level shifter (no margin proof). B (#147): C3 USB back-feeds `+5V_Boot` (4.67 V, by design); main board J7.3 reads 0 V, so U15 is the sole `+3.3V Boot` source; R1/R2 fitted 470 Ω/150 Ω. Open: [HSE cold starts and HSI fallback](#rev-d-f405-usb-clock-bench-check-152) (#152), with the original CH1 anomaly and unverified shutdown recorded below. |
| 4 | Pin ownership ↔ firmware | WP2 source aligned; boot/console smoke test passed | C: [as-built pin map](HAT_REVD_PIN_AND_SUPPORT_CONTRACT.md#as-built-my_edits-pin-map-2026-12-12); F405 console is USB CDC only, PB6/PB7/PD2 remain unconfigured, PC0/PC1 definitions removed, and UART4 initializes without sending boot text. B (2026-12-12): flashed by ST-Link (`Verified OK`); USB CDC enumerated; non-truncated `BOOTLOG` includes AW INT HIGH and `output: boot CH1=OFF CH2=OFF`; `CMD:GET OUTPUT` read back both channels OFF. No rails were switched or voltage-tested; see the smoke-test record below. |
| 5 | Custom UART4 loader + recovery | Closed with documented bench exceptions (#149) | B: UART updates and rejection passed; the previous app survived an interrupted staging transfer, a breakpoint-controlled installation interruption recovered the staged image, and ST-Link restored a deliberately erased active sector. Both outputs were reportedly near 0 V when monitored during connect-under-reset, one complete update and a staging interruption. See [F405_UART4_LOADER.md](F405_UART4_LOADER.md) for evidence limits. Power loss during a flash pulse, output voltages during interrupted installation recovery and BOOT0-high behavior remain unverified. |
| 6 | C3 comms/network | Link done (#148); network deferred | C: `esp32c3-supermini-bridge/` (env `esp32c3`, CI-built): USB CDC ↔ UART4 bridge, `C3:PING`/`C3:INFO` local stub. F405 serves a read-only UART4 `CMD:` link (`PING`, `ECHO`, `GET OUTPUT/STATE/ILIM`; writes → `ERR:READONLY`); console `C3` counters; f405rg UART buffers 256 B. B (2026-12-12): F405 flash backed up, then flashed by ST-Link (`Verified OK`); C3 (MAC `e8:3d:c1:83:58:34`) flashed over its USB. `scripts/c3_link_check.py` passed all PC → C3 → F405 checks and a 30 s burst (2,776/2,776 echoes, 0 overflows). Loop timing read over SWD: average 2.54 µs idle vs 2.57 µs during the burst; `loop_max_us` stayed 95,456 (AHT20 refresh). Reflashing the C3 while the F405 ran did not reset the F405 (link counters continuous, no junk lines); outputs read back OFF throughout. Open: network role (#82), raw UART4 loader transport (gate 5). |
| 7 | Memory/runtime budgets | WP5 done; stack and loop measured on board | C: `pio run -e f405rg` reports 70,308 B of 1 MiB flash and 10,300 B of 128 KiB static RAM. B (2026-12-12): `BUDGET` reports `stack_peak=1360B stack_budget=119744B stack_headroom=118384B`; `loop_max_us` was 10,297 before the first 60 s summary and 94,466 after it, with `loop_avg_us=2`. The roughly 95 ms maximum comes from the 60 s AHT20 refresh (fixed 80 ms conversion wait), not from a control-loop stall. Peak stack exceeds the linker's 1 KiB `_Min_Stack_Size` reservation; see the [WP5 measurement record](#rev-d-f405-wp2wp5-board-smoke-test-2026-12-12). The proposed flash map does not change the deployed layout. |
| 8 | Layout / DRC / connectivity | Done (retrospective) | C: KiCad 10.0.6 ERC 4 errors (unflagged unused pins) / 8 warnings; refilled DRC 0 unconnected, 16 violations (0.15 mm neck-downs, J8 hole clearance) and 4 value-only parity warnings. Run after ordering; findings feed #95. |
| 9 | Bench validation | Partial; rest deferred (new issue) | B: boot OFF readback, CH1/CH2 switching no-load and 10 Ω, calibrated current within 1 %, CrowPanel control accepted. B (#147): persistence across a cold power cycle, F405 + C3 dual USB, boot-OFF after reset. Found: outputs hold their last state while the F405 is held in reset or halted (#153). Deferred: brownout and halt tests (#153), loader update interruption (UART4 loader issue), fault latency (#77/#95). |
| 10 | Indicator policy | Firmware implementation in progress; board acceptance open | Tracked in #125; F405 D12/D13 source policy is implemented on this branch. |

Superseded checklist notes: the UART4 routing (`PC10 → GPIO0`,
`PC11 ← GPIO1`) and the fresh ERC/DRC/netlist are now confirmed from source
(rows 4 and 8). Pad-level polarity on the physical board, clean USB restart,
invalid-image ST-Link recovery and the loader protocol remain board work in
the deferred issues.

#### Rev-D F405 WP2/WP5 board smoke test (2026-12-12)

Before programming, backed up the complete 1 MiB internal flash to a local
file outside the repository. ST-Link identified the target as STM32F405xx
(device ID `0x413`, 1 MiB flash); `pio run -e f405rg -t upload` completed and
reported `Verified OK`. The new image enumerated as USB CDC `0483:5740`.
`BOOTLOG` was complete and included `aw95xx boot: int_en p0=0x3F p1=0xFF OK
INT=HIGH` and `output: boot CH1=OFF CH2=OFF`. `CMD:GET OUTPUT` returned
`ACK:OUTPUT CH1=OFF CH2=OFF` on two read-only checks, and `HELP` listed
`BUDGET`.

The first image's `BUDGET` painted only the 1 KiB linker stack reservation
and saturated (`stack_peak>=1024B`, `loop_max_us=95469`). The paint was then
widened to the free gap between the heap break and MSP. That image was
reflashed (`Verified OK`); `BOOTLOG` again showed `output: boot CH1=OFF
CH2=OFF`, and `CMD:GET OUTPUT` read both channels OFF before and after the
measurements.

| Time after flash | `BUDGET` |
|---|---|
| ~7 s (before the first 60 s summary) | `stack_peak=1360B stack_budget=119744B stack_headroom=118384B`; `loop_max_us=10297 loop_avg_us=2` |
| ~76 s (after it) | `stack_peak=1360B stack_budget=119744B stack_headroom=118384B`; `loop_max_us=94466 loop_avg_us=2` |

The peak main-stack use is 1,360 B, including `setup()` and one 60 s summary
cycle. That is 336 B above the linker's 1 KiB `_Min_Stack_Size`, which is
only a link-time reservation. About 116 KiB of paint above the heap remained
intact, so no heap/stack collision was approached. The loop maximum rose from
~10 ms to ~94 ms only across the first 60 s tick. That tick runs
`readAht20Now()`, which waits a fixed 80 ms for the AHT20 conversion. The
~95 ms maximum is therefore periodic sensor housekeeping, not a control-loop
stall. The ~10 ms pre-tick maximum came from other periodic I2C/telemetry
work and was not attributed individually. Both outputs were confirmed OFF; no
channel was switched, no output voltage or load was measured, and the smoke
test is not rail or protection qualification. The map below remains a
proposal only.

### Rev-D F405 flash and runtime budgets (WP5)

Proposed **future** partitioning of the F405RG's 1 MiB internal flash. Ranges
are inclusive; sectors 0–3 are 16 KiB each, sector 4 is 64 KiB, and sectors
5–11 are 128 KiB each.

| Sectors | Address range | Capacity | Proposed use |
|---|---|---:|---|
| 0–3 | `0x08000000`–`0x0800FFFF` | 64 KiB | UART4 loader and reset vectors |
| 4 | `0x08010000`–`0x0801FFFF` | 64 KiB | Reserved internal config/loader metadata |
| 5–7 | `0x08020000`–`0x0807FFFF` | 384 KiB | Active application slot |
| 8–10 | `0x08080000`–`0x080DFFFF` | 384 KiB | Staged application slot |
| 11 | `0x080E0000`–`0x080FFFFF` | 128 KiB | Unallocated reserve |

This map is not programmed or enforced. The current app still boots at
`0x08000000`; linker and vector offsets are unchanged. Persistent application
config, including calibration, still uses the external SPI W25Q128's 4 KiB
sector at `0x002000` (`FLASH_CFG_ADDR` in `stm32-bluepill-bringup/src/main.cpp`).
The separate bring-up scratch sector is `0x001000`. No data is migrated to
internal flash; loader implementation and recovery testing are deferred.

On F405 USB CDC, `BUDGET` reports `stack_peak`, `stack_budget` and
`stack_headroom` in bytes. Early in `setup()`, firmware paints the free RAM
from 1 KiB above the heap break up to the live MSP. `stack_budget` is that
painted span. `stack_peak` is measured from the top of RAM down to the
deepest changed word, including interrupts on MSP. `stack_headroom` is the
intact paint left above the current heap break. Heap growth into the paint
after boot is excluded from the scan. A `>=` peak means no intact paint
remained, so the peak is a lower bound. Pre-`setup()` peaks are not measured.
`loop_max_us` and `loop_avg_us` cover completed `loop()` calls since boot,
including blocking work and interrupts but excluding `setup()` and the
Arduino core's work outside `loop()`. These are observations, not timing limits.

### Rev-D F405 initial bench record

The user reports the assembled F405/SuperMini HAT matches the preserved
`My_Edits` PCB in `hardware/kicad/dsp-regulator-hat-rev-d-full/`. This is
operator-reported board identity, not an independent full assembly or
net-by-net verification. The earlier hierarchical starter is a different
source. These tests used isolated diagnostic images, not the main `f405rg`
application, which still had pin conflicts at the time.

| Step | Evidence and limits |
|---|---|
| Initial power and debug | User supplied 5 V with a 185 mA current limit, observed about 35 mA and measured `+3.3V_Boot` at 3.28 V; STM32Cube/ST-Link read MCU metadata. ST-Link subsequently programmed and verified the test images. Invalid-image recovery, reset safety, and BOOT0 behavior remain untested. |
| D12/D13 | User confirmed both installed WS2812B pixels blinked from PB12 at low brightness and supply behavior remained normal. User reported no level shifter; operation on this board does not establish guaranteed 3.3 V-to-5 V input-level margin. |
| Native USB | The isolated CDC image enumerated as `0483:5740` on Windows COM4; repeated heartbeat and host-to-device echo were observed. The user also saw serial output. Other cable/power sequencing and long-term stability remain unverified. |
| Local I2C | PB8/SCL and PB9/SDA at 100 kHz accessed the on-HAT AHT20 at `0x38`; repeated status `0x18` and plausible temperature/humidity readings were observed. The diagnostic does not validate measurement accuracy or check the frame CRC. |
| Connected main board | User subsequently reported powering the HAT from the main board and connecting I2C. The diagnostic repeatedly received ACKs at `0x40`, `0x41`, and `0x58`, expected by the existing firmware for two INA3221s and an AW9523, while AHT20 readings continued. The actual main-board revision and wiring were not independently verified. ACKs do not identify devices or validate INA measurements, AW outputs, bus voltage/pull-ups, rail sharing, or safe operation. |
| CrowPanel UDI | The isolated F405 diagnostic was flashed and verified on 2026-12-04. Two Setup refreshes each produced all three `ACK:DIAG GET ...` responses on the panel console; `EVT:DIAG READY` was also observed. These replies contain no output or current-limit values. Clean-restart behavior, malformed-input handling on hardware, telemetry and control remain unverified. See the [display tracker](display-project/crowpanel-screens-tracker.md#live-uart-diagnostic). |

#### Rev-D F405/SuperMini qualification (#147, 2026-12-12)

**Read-only repeat on the installed image** (reported flashed in [PR #146][revd-146];
flash contents were not re-verified): Windows enumerated F405 USB CDC
`0483:5740` on COM4. `BOOTLOG` ended without truncation and replayed
`output: boot CH1=OFF CH2=OFF` and `[CFG] REC r=O d=0 s=0`.
`CMD:GET OUTPUT` returned `ACK:OUTPUT CH1=OFF CH2=OFF`; `QSTATE` returned
`p0=0x00 c0=0xC0`. `BUDGET` reported `stack_peak=1360B stack_budget=119744B
stack_headroom=118384B`, `loop_max_us=94466 loop_avg_us=2`. `CALSHOW` matched
the boot calibration (`ig5=0.74194`, `ig3=0.70602`). No image, configuration,
output state, power, or wiring was changed. Neither register readback nor
replaying an earlier boot establishes output voltage or reset/halt safety.

##### Bench results (2026-12-12, closes #147)

Setup: Rev-C regulator + Rev-D HAT, 12 V current-limited bench supply, no
loads. Image: `f405rg` from `main` after the #148 UART4 link (PR #151);
console readback over F405 USB CDC (COM4). Voltages are operator meter
readings.

| Check | Setup and stimulus | Observed | Result |
|---|---|---|---|
| Reset (S1 held) with CH1 ON | CH1 ON at no load (`QSTATE p0=0x02`); hold HAT S1, then release | CH1 5 V before, **5 V while held**, 0 V ~3 s after release; `BOOTLOG` `output: boot CH1=OFF CH2=OFF`, `p0=0x00` | **Pass on release; fails safe-while-held.** The regulator AW9523 latches gate state (its `~RST` is not tied to F405 NRST). Tracked in [#153](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/153) |
| ST-Link halt with output ON | Not run (owner decision) | Same latch mechanism as reset-held: outputs keep their last state for the whole halt | **Deferred → #153** |
| Brownout | Not run | No slow input-dip test performed | **Deferred → #153** |
| Power-cycle persistence | 12 V off and all USB (F405, C3, CrowPanel) unplugged ~10 s; restore 12 V + F405 USB | `[CFG] Loaded`, `[CFG] REC r=O d=0 s=0`; `CALSHOW` unchanged (`ig5=0.74194`, `ig3=0.70602`); boot and live `GET OUTPUT` both OFF | **Pass** |
| C3-only USB back-feed | HAT isolated, 12 V and other USB off; SuperMini USB only | `+5V_Boot` 0 V → **4.67 V** with C3 USB → 0.0112 V unplugged | **Pass (by design)**: owner confirms the SuperMini powers `+5V_Boot` intentionally |
| Main board drives J12.3? | HAT unplugged, Rev-C main board on 12 V; measure regulator J7.3 (`+3.3V Boot`) | **0 V** | **Pass**: main board does not source the rail; U15 on the HAT is the only source |
| F405 + C3 dual USB | Both USB connected; #148 bench run (PR #151) | Both enumerate; PC→C3→F405 echo 2776/2776; reflashing C3 did not reset F405; outputs OFF throughout | **Pass** |
| Fitted R1/R2 | Operator check of fitted parts | **470 Ω / 150 Ω** (PCB values, not schematic 2.2 kΩ/1.5 kΩ) | **Recorded**; schematic parity fix goes to #95 |
| SuperMini mechanical | Holes, USB/body envelope, height, antenna clearance | Operator: OK | **Pass** |
| USB clock (HSI → HSE) | Owner decision | Baseline firmware used HSI; USB FS timing not qualified | **Deferred → [#152](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/152)** |
| Fan PWM/tach | Owner decision | Not exercised | **Deferred** to parked fan issues (#31–#36) |
| Fault latency | Owner decision | No per-channel, firmware-readable fault path on the fitted hardware | **Deferred** (#77 limits; Rev-E #95) |

No overload, OCP, or current-limit qualification is implied.

Loader update-interruption tests are outside #147. PR #146 merged into the
completion-plan branch, whose content landed on `main` with the #145 squash
(`main` at `2bc4a7c` has the same tree as #146's merge `cd8e41b`).

[revd-146]: https://github.com/Phil-CIA/Development-Station-Power-Supply/pull/146

#### Rev-D F405 USB clock bench check (#152)

**Bench status: clock/recovery checks passed on repeat; original anomaly
unresolved and final shutdown unverified.** `f405rg` attempts the
fitted 8 MHz HSE crystal before configuring the PLL (168 MHz SYSCLK and 48 MHz
USB). On HSE timeout, it uses HSI with the same nominal frequencies. HSI keeps
the controller running but is not a qualified USB full-speed timing reference.

Bench evidence to date:

- Five initial HSE cold starts passed: native F405 USB CDC enumerated, `CLOCK`
  reported HSE, complete boot logs showed boot outputs OFF, and `GET OUTPUT`
  reported both channels OFF.
- Forced HSE timeout passed: SWD cleared `HSEON` and confirmed `HSERDY` clear;
  the resumed firmware reported HSI with `HSE_TIMEOUT` over SuperMini UART4,
  with both outputs reported OFF.
- On the subsequent recovery power-up, SuperMini UART4 reported HSE but
  `GET OUTPUT` reported CH1 ON / CH2 OFF. The operator measured about 5 V at
  CH1. Only SuperMini USB was connected; F405 native USB did not enumerate, so
  no recovery `BOOTLOG` was captured. This does not establish whether the
  anomaly came from startup, a retained/other power path, or another cause.
- A controlled repeat was then run with 12.0 V input current-limited to 300 mA,
  no loads, and only F405 native USB (`COM4`, `0483:5740`) connected; the
  SuperMini USB was disconnected. Supply current stayed below the limit and
  the CH1 meter reading stayed below 0.1 V. The full `BOOTLOG` reported
  `CLOCK source=HSE`, `aw95xx boot: p0 forced low (0x00)`, and
  `output: boot CH1=OFF CH2=OFF`. `CLOCK` returned HSE,
  `CMD:GET OUTPUT` returned `ACK:OUTPUT CH1=OFF CH2=OFF`, and `QSTATE` returned
  `p0=0x00 c0=0xC0` with all channel bits low. No state-changing command was
  sent. The initial CH1 anomaly was not reproduced; its cause remains unknown.
- Final shutdown after this repeat was not verified. Do not claim the bench
  session ended powered down or that CH1 was re-measured at 0 V afterward.

1. Record the board and exact firmware revision. Confirm both outputs are
   OFF, disconnect loads, preserve the existing image for ST-Link recovery,
   and program the `f405rg` build.
2. Perform five cold starts with all power paths removed between attempts,
   including SuperMini USB backfeed. On each start, confirm native USB CDC
   enumerates, `CLOCK` reports `source=HSE`, and `CMD:GET OUTPUT` replies
   `ACK:OUTPUT CH1=OFF CH2=OFF`. Capture a non-truncated `BOOTLOG` with
   `CLOCK source=HSE` and `output: boot CH1=OFF CH2=OFF`.
3. With the outputs still OFF, use ST-Link/SWD to stop immediately after
   HSE is enabled in the oscillator startup call, before PLL selection.
   Clear `HSEON` in `RCC_CR`, confirm `HSERDY` is clear, remove the breakpoint,
   and resume so the normal startup wait times out. Leave the native F405
   USB cable disconnected. Through the SuperMini USB port, `CMD:GET CLOCK`
   must return `ACK:CLOCK source=HSI reason=HSE_TIMEOUT usb_timing=unqualified`
   and `CMD:GET OUTPUT` must confirm both outputs OFF. Remove the injection
   and verify a clean HSE cold start.

Record native USB results separately from clock-source and output readback.
Enumeration on HSI does not qualify USB timing; passing the HSE smoke test
is not electrical compliance testing. Boot-OFF readback is after
initialization and does not cover the reset-held or debugger-halted case (#153).
Keep #152 open until the bench is safely shut down and the unexplained initial
CH1 observation has a disposition.

#### Rev-D first light (2026-12-10)

Image: `f405rg` from PR #140 at `7e00935a148fdedce00f2275f27c2aef2dc17e07`;
`pio run -e f405rg` passed and ST-Link upload completed with `Verified OK`.
The pre-flash 1 MiB internal-flash backup is outside the repository; its
SHA-256 is
`EA32E1798718639E2E19D27A7C0140D895EB72333F77EFD9409230040E8D5B8C`.
The full console/build/ST-Link transcript is also outside the repository.

The native USB CDC port was COM4 (`0483:5740`). It disconnected during the
approved reset and re-enumerated after the one-time boot messages, so the
expected `output: boot CH1=OFF CH2=OFF` and
`aw95xx boot: int_en p0=0x3F p1=0xFF OK INT=HIGH` lines were not captured.
No `boot OFF not confirmed` line was observed. Live C1/C2/C3 readback
confirmed both outputs OFF, `p0=0x00`, fault sample OK, and INT HIGH. With the
regulator INT wire reconnected, J18.4 measured 3.28 V to GND.

| Step | Command | Reply | QSTATE | Meter V | INA V/I | Supply current | Result |
|---|---|---|---|---|---|---|---|
| C1 | `CMD:GET OUTPUT` | `ACK:OUTPUT CH1=OFF CH2=OFF` | not read | CH1 0.000; CH2 0.000 | not read | not recorded | PASS |
| C2 | `QSTATE` | `p0=0x00`, all gate bits 0 | `0x00` | CH1 0.0035; CH2 0.0035 | not read | not recorded | PASS |
| C3 | `FAULTDIAG` | `sample=OK P0.6=HIGH P0.7=HIGH`, INT before/after HIGH | not read | CH1 0.0035; CH2 0.0035 | not read | not recorded | PASS |
| C4 | `CMD:OUTPUT CH1 ON` | `ACK`, then `EVT:OUTPUT CH1 ON` | not read in this step | CH1 5.0423; CH2 0.0031 | not read in this step | 0.217 A | PASS |
| C5 | `QSTATE`, `INANOW` | `p0=0x02`; INA read succeeded | `0x02` (`Q2=1`) | CH1 5.043; CH2 0.0031 | 5 V CH1 5.048 V / 1.40 mA | 0.217 A | PASS |
| C6 | `CMD:STOP ALL`, `QSTATE` | `ACK:STOP ALL`, `EVT:OUTPUT OFF`; all gate bits 0 | `0x00` | CH1 0.0036; CH2 0.0031 | not read | 0.210 A | PASS |
| C7 | `CMD:OUTPUT CH2 ON`, `QSTATE`, `INANOW` | `ACK`, `EVT:OUTPUT CH2 ON`; INA read succeeded | `0x08` (`Q5=1`) | CH1 0.0034; CH2 3.3155 | 3V3 CH1 3.320 V / 0.60 mA; CH2 3.320 V / 0.40 mA | 0.212 A | PASS |
| C8 | `CMD:STOP ALL`, `QSTATE` | `ACK:STOP ALL`, `EVT:OUTPUT OFF`; all gate bits 0 | `0x00` | CH1 0.0036; CH2 0.0032 | not read | 0.210 A | PASS |
| C9 | `CMD:OUTPUT CH1 ON`, then `CMD:OUTPUT CH2 ON`; `QSTATE`, `INANOW` | both ACK/EVT pairs; both INA rails present | `0x0A` (`Q2=1`, `Q5=1`) | CH1 5.044; CH2 3.3163 | 5 V 5.048 V / 1.40 mA; 3V3 3.320 V / 0.60 mA | 0.219 A | PASS |
| C10 | `CMD:OUTPUT CH1 OFF`, `QSTATE` | `ACK`, `EVT:OUTPUT CH1 OFF` | `0x08` (`Q5=1`) | CH1 0.0038; CH2 3.3165 | not read | 0.214 A | PASS |
| C11 | `CMD:STOP ALL`, `QSTATE` | `ACK:STOP ALL`, `EVT:OUTPUT OFF`; all gate bits 0 | `0x00` | CH1 0.0032; CH2 0.0035 | not read | 0.213 A | PASS |
| C12 | `CMD:OUTPUT ON`, `QSTATE`, safety `CMD:STOP ALL` | expected `ERR:OUTPUT ON unsupported`; then STOP ACK/OFF | `0x00` | CH1 0.0036; CH2 0.0031 | not read | 0.212 A | PASS (negative test) |
| D1 | 10 ohm on CH1, `CMD:OUTPUT CH1 ON`, then `QSTATE`, `INANOW` | ACK/EVT ON, then unexpected `p0=0x00`; safety STOP ACK/OFF | `0x00` / `c0=0x00` immediately after ACK | CH1 0 V reported after STOP; CH2 not recorded | 5 V CH1 0.000 V / 0.00 mA; 3V3 all 0.000 V | 0 A reported after STOP | FAIL |
| D1 retry | 10 ohm on CH1, `CMD:OUTPUT CH1 ON` | ACK/EVT ON, then USB CDC COM4 disappeared before QSTATE/INA; after re-enumeration, safety STOP ACK/OFF and `FAULTDIAG` remained clear | `0x00` after STOP | CH1 0 V; CH2 0 V after STOP | QSTATE/INA not captured before disconnect | 210 mA reported | FAIL |
| D2 | 10 ohm on CH2 | not run | — | — | — | — | NOT RUN |

Part C confirmed no-load mapping: CH1 followed AW P0.1 / `Q2`, and CH2
followed AW P0.3 / `Q5`. D1 did not establish loaded 5 V operation under the
connected 10 ohm load: immediately after ACK, QSTATE showed `p0=0x00` and
INA showed 0 V; the operator then reported 0 V on CH1 after the safety STOP.
`FAULTDIAG` after STOP still reported `sample=OK`, both fault sums HIGH, and
INT HIGH. D2 was not attempted. Therefore the physical channel mapping is
confirmed for no-load operation, while loaded operation is not yet validated.
The D1 retry also disappeared from USB CDC immediately after the ACK/EVT ON
pair and did not allow an immediate QSTATE/INA sample. It re-enumerated, then
STOP ALL restored and confirmed `p0=0x00`; both outputs measured 0 V and the
supply display showed 210 mA. A follow-up `FAULTDIAG` still reported OK/HIGH
fault inputs with INT HIGH. This does not support blaming AW9523 INT for the
loaded reset/dropout; the failure mechanism remains open.

A subsequent live-load test enabled CH1 with no load first and verified
5.048 V by INA with `p0=0x02`. The operator then connected the 10 ohm load
while CH1 was ON and reported that the controller did not stay running and
that the +3.3V_Boot rail appeared to be pulled down. No successful live-load
voltage or current readings were captured before the controller became
unavailable. This operator observation shifts the likely failure class toward
a +3.3V_Boot collapse/MCU reset, but no rail-voltage trace or direct meter
reading was captured to prove the cause.

Follow-up analysis: D1's `c0=0x00` immediately after the ACK shows the
regulator AW9523 itself reset; it is powered from +3.3V Boot. In the
regulator netlist, CH1, CH2 and +5V_Boot are separate LM2596 bucks sharing one
+12V input behind F1 and RT1 (5 Ω cold NTC). +3.3V Boot comes from the HAT,
derived from +5V_Boot. A CH1 load can therefore only collapse +3.3V Boot
through the shared 12 V input: the bench-supply current limit or the RT1 drop
are the leading suspects. Diagnosis steps are in
`docs/REVD_FIRST_LIGHT_RUNSHEET.md` Part E. The firmware now detects an AW
reset, re-initialises it and forces both channels to a confirmed OFF, so a
reset no longer leaves `GET OUTPUT` claiming ON.

#### Rev-D loaded dropout diagnosis (Part E, 2026-12-10)

Image: current `phil-cia-project-status-reset` at `87a83c7`, which includes
`be20011`; `pio run -e f405rg` passed and ST-Link upload reported
`Verified OK`. The pre-flash 1 MiB backup is outside the repository; SHA-256
`D47BC9EDBC0EE8AD350F058597966841B3632767DDC705E7963C006C46EA48CB`.
The full console/build/ST-Link transcript is also outside the repository.

Boot log lines were not captured over USB CDC because the F405 printed about
150 ms after reset, before Windows reattached COM4. This is enumeration
timing, not a fault. State was verified by read-back: `GET OUTPUT` reported
CH1=OFF/CH2=OFF, `QSTATE` reported `p0=0x00 c0=0xC0` with all Q bits 0,
`INTDIAG` reported `INT=HIGH int_p0=3F int_p1=FF`, and `FAULTDIAG` reported
`sample=OK P0.6=HIGH P0.7=HIGH INT_before=HIGH INT_after=HIGH`. J18.4 measured
3.28 V to GND.

Part E was meter-only; no scope was available on J7.3/J7.4.

| Step | Action/command | Reply | QSTATE | J3 / J7.4 / J7.3 / J7.2 V | CH meter V | INA V/I | Supply current / CC | Result |
|---|---|---|---|---|---|---|---|---|
| E1 | Set supply to 12.0 V; current limit adjusted above the requested 1.2 A setting | no command | `0x00` / `c0=0xC0` from Step C | not measured | outputs OFF | not read | limit reported 1.285 A; idle 211 mA; CC OFF | PASS for limit-margin test |
| E2 | No load; `CMD:OUTPUT CH1 ON`, `QSTATE`, `INANOW`, then STOP ALL | ACK/EVT ON; expected gate bit; STOP ACK/EVT OFF | ON `0x02` / `c0=0xC0`; after STOP `0x00` / `c0=0xC0` | J3 not recorded; J7.4 11.95; J7.3 3.28; J7.2 not recorded | CH1 not reported in this pass; prior console state ON | 5 V CH1 5.048 V / 1.40 mA; input 11.248 V / 153.33 mA | 217 mA; CC OFF | PASS |
| E3 / D1-equivalent | 10 ohm on CH1; `CMD:OUTPUT CH1 ON`, `QSTATE`, `INANOW`, then STOP ALL | ACK/EVT ON; expected gate bit; STOP ACK/EVT OFF | ON `0x02` / `c0=0xC0`; after STOP `0x00` / `c0=0xC0` | J3 11.99; J7.4 11.95; J7.3 3.28; J7.2 not required because rails held | CH1 5.00099 V; CH2 not reported during ON; both 0 V after STOP | 5 V CH1 5.032 V / 64.40 mA; input 10.400 V / 386.67 mA | 480 mA; CC OFF throughout | VOLTAGE PASS; INA current criterion FAIL |
| E4 | `CMD:STOP ALL` | `ACK:STOP ALL`, `EVT:OUTPUT OFF` | `0x00` / `c0=0xC0` | not remeasured | CH1 0 V; CH2 0 V | not read | not reported after STOP | PASS |
| D1 | E3 above used the 10 ohm CH1 D1 condition; operator declined a redundant second CH1 run | ACK/EVT ON and stable gate state | `0x02` / `c0=0xC0` | as E3 | CH1 5.00099 V, inside 4.75-5.25 V | 64.40 mA is far outside 10% of V/R (`about 0.500 A`) | 480 mA; CC OFF | RAIL PASS; FORMAL INA FAIL |
| D2 | 10 ohm on CH2; `CMD:OUTPUT CH2 ON`, `QSTATE`, `INANOW`, then STOP ALL | ACK/EVT ON; STOP ACK/EVT OFF | ON `0x08` / `c0=0xC0`; after STOP `0x00` / `c0=0xC0` | J3 11.95; J7.4 11.95; J7.3 3.287; J7.2 not measured because rails held | CH2 3.3082 V; CH1 0 V | 3V3 CH1 3.320 V / 44.80 mA; input 10.872 V / 311.11 mA | 336 mA; CC OFF | RAIL PASS; FORMAL INA FAIL |

Proven from this run: with the current limit increased to 1.285 A, the HAT
and both loaded rails remained running; CH1 held 5.00099 V at a 480 mA
supply load, CH2 held 3.3082 V at a 336 mA supply load, J7.4 held essentially
steady, J7.3 stayed at about 3.28 V, and J3 was 11.95-11.99 V. AW9523 state
remained `c0=0xC0` during both ON tests. The original approximately 300 mA
limit could not support the approximately 480 mA CH1 loaded case, so the
current-limit suspect is strongly supported as the cause of the earlier
dropout. RT1 is not supported as the cause at this load because E3 showed
only about 0.04 V from J3 to J7.4. The +3.3V_Boot/HAT path is also not
supported as the initiating cause because J7.3 held 3.28 V in E3. These are
meter-only conclusions; no transient scope trace proves inrush behavior.

The console's INA current values do not match the bench supply/load-current
scale: CH1 reported 64.40 mA while the supply increased to 480 mA and CH2
reported 44.80 mA while the supply was 336 mA. Therefore D1 and D2 pass the
voltage/running criterion but do not pass the documented INA-current accuracy
criterion. Outputs were left OFF after D2.

#### Rev-D current calibration (Part F, 2026-12-10)

Image: `f405rg` at `b94a68b`; build and ST-Link upload passed. Continuation
image `c2dbb0f` adds the calibrated-telemetry lines and was also built and
uploaded with `Verified OK`. The 1 MiB pre-flash backup is outside the
repository, SHA-256
`DE22098C5471B84512A35F9D30270AE2293C9E2913A575D4AB23EDECFBC77907`.
The full console/build/ST-Link transcript is outside the repository.

F1 `BOOTLOG` contained both required lines and reported the initial 5 V and
3V3 gains as `ig=1.00000 ioff_mA=0.00`. `CALSHOW` confirmed those values.

| Step | Command/action | INA mA | Ammeter mA | Ratio / CALSET | CALSHOW / reply | Result |
|---|---|---:|---:|---|---|---|
| F1 | `BOOTLOG`, `CALSHOW` | not applicable | not applicable | not applicable | 5 V and 3V3: `ig=1.00000 ioff_mA=0.00` | PASS |
| F2 first attempt | 10 ohm CH1 + series ammeter; `CMD:OUTPUT CH1 ON`; `INANOW`; `INARAILS` | 560.00 | 458 | `560 / 458 = 1.22271` | `ACK/EVT OUTPUT CH1 ON`; INA 5.032 V | FAIL ratio gate: below 1.25 |
| Safety after first F2 | `CMD:STOP ALL`, `QSTATE`, `CMD:GET OUTPUT` | not read | not reported | no `CALSET` sent | STOP `ERR:... write fail CH1=UNKNOWN CH2=UNKNOWN`; QSTATE P0 readback unavailable; GET reports both UNKNOWN | FAIL; operator physically turned supply off |
| Retry F2 | Clean power cycle; 10 ohm CH1 + series ammeter; ON, `INANOW`, `INARAILS` | 620.00 | 460 | `620 / 460 = 1.34783` | ACK/EVT ON; INA 5.032 V; STOP ACK/OFF afterward | PASS ratio gate, near upper 1.35 limit |
| F3 | `CMD:STOP ALL`, compute gain, `CALSET 5V 1 0 0.74194 0`, `CALSHOW` | 620.00 raw | 460 | `ig5 = 460 / 620 = 0.74194` | 5 V `ig=0.74194`; 3V3 `ig=1.00000` | PASS write/readback |
| F4 first check | `CMD:OUTPUT CH1 ON`, `INANOW`, then STOP ALL | 620.00 raw | 458 | raw-to-ammeter difference 35.37% | ACK/EVT ON; old `INANOW` showed no telemetry-calibrated line; STOP ACK/OFF | SUPERSEDED: raw line checked by mistake |
| F4 continuation recheck | `c2dbb0f`: CH1 10 ohm; ON, `INANOW`, then STOP ALL | raw 622.00; calibrated 461.49 | 460 | calibrated difference `0.324%` | `ina cal 5V: 461.49mA (telemetry)`; final QSTATE `0x00 c0=0xC0` | PASS |
| F5 continuation | Move 10 ohm + series ammeter to CH2; `CMD:OUTPUT CH2 ON`, `INANOW` | raw 430.00; calibrated 430.00 with `ig3=1.00000` | 306 | `430 / 306 = 1.40523` | ACK/EVT ON; CH2 3.320 V; then STOP ACK/OFF | FAIL ratio gate: above 1.40 |
| F5 CH2-approved re-run | Operator approved a CH2-only rerun limit of 1.25-1.55; 10 ohm + series ammeter on CH2; `CMD:OUTPUT CH2 ON`, `INANOW`, STOP ALL | raw 432.00; calibrated 432.00 with `ig3=1.00000` | 305 | `432 / 305 = 1.41639` | ACK/EVT ON; CH2 3.301 V; supply 0.331 A; CC OFF; STOP ACK/OFF | PASS under operator-approved limit |
| F6 continuation | `CALSET 3V3 1 0 0.70602 0`, `CALSHOW` | 432.00 raw | 305 | `ig3 = 305 / 432 = 0.70602` | 3V3 `ig=0.70602`; 5 V `ig=0.74194` preserved | PASS write/readback |
| F7 continuation | `CMD:OUTPUT CH2 ON`, `INANOW`, then STOP ALL and GET OUTPUT | raw 430.00; calibrated 303.59 | 0.306 A (306 mA) | calibrated difference `0.787%` | `ina cal 3V3: 303.59mA`; CH2 3.3086 V; STOP ACK/OFF; GET `CH1=OFF CH2=OFF` | PASS |

The first attempt was stopped without calibration because its raw ratio was
below the documented gate. On the clean retry, F2 passed at 1.34783 and
`ig5=0.74194` was written and read back successfully. F4 nevertheless
reported the same 620.00 mA as before calibration, versus a 458 mA series
ammeter reading. That first F4 conclusion is superseded: the line was raw
hardware-current output, and `CALSET` gain applies only to telemetry.
At `c2dbb0f`, `ina cal 5V` reported 461.49 mA against a 460 mA ammeter
reading, so F4 passes. The CH2 raw ratio was 430/306 = 1.40523, above the
1.40 gate, so F6/F7 were stopped without a 3V3 `CALSET`; `ig3` remains
1.00000. The F5 bench-supply current was reported as 0.333 A and CC was
OFF. The operator then approved a CH2-only rerun limit of 1.25-1.55 without
changing or relabeling that earlier FAIL. Under that approved limit, F5
re-ran at 432/305 = 1.41639 and passed; `ig3=0.70602` was written and read
back without changing `ig5=0.74194`. F7 passed with 303.59 mA calibrated
telemetry against a 306 mA series ammeter reading. Final GET OUTPUT reported
both channels OFF. No firmware was edited during the bench run.

The 0x41 CH3 incoming monitor remains outside the CALSET 5V/3V3 paths and
still uses its 18 mOhm shunt value.

Reproducible isolated LED, USB, I2C, and UDI test projects are under
`stm32-bluepill-bringup/revd_*_test_project/`; the UDI diagnostic was the last
image flashed. The earlier I2C image sends AHT20 measurement commands and may
initialize that sensor, but does not configure the INA or AW devices or
initialize rail-control pins.
Flash backups were preserved in the bring-up session's files and are not part
of this repository.

Remaining gates include complete source/pin reconciliation, main-board
connector and power-domain review, I2C electrical margins and device register
verification, output-safe states, fault protection, C3 and UART4 loader,
recovery, USB power sequencing, and fresh ERC/DRC. Refer to issue #126;
these partial observations do not close its implementation or release gates.

### Rev-D F405 startup and pin alignment (`firmware/revd-f405-full-image`)

The main `f405rg` application's pin map now matches a KiCad 10.0.6 netlist
export of the committed `DSP-Regulator-HAT-Rev_D_My_Edits.kicad_sch` (U1):

| Firmware symbol | Before | Now | Schematic net |
|---|---|---|---|
| `PIN_AW9523_INT` | PC4 | PB14 (pad 35) | `AW9523_INT` → J18 pin 4 (regulator I2C connector) |
| `PIN_STATUS_LED` | PC13 heartbeat | PB12 (pad 33), not driven | `Status_LED` → D12 WS2812B DIN; PC13 goes only to J19 pin 8 |
| `PIN_ISET_5V` / `PIN_ISET_3V3` | PA0 / PA1 | unused (`-1`) | no-connect; CH1/CH2 enables are AW9523 P0.0/P0.5 |
| `PIN_SR_LATCH` | PA4 | unused (`-1`) | no-connect; Rev-D has no shift register |

Unused pins are guarded rather than configured, and the heartbeat toggle is
F103-only. The boot output policy is board-scoped (`BOOT_FORCES_OUTPUT_OFF`):
the F405 always starts with outputs OFF, keeping a saved `d9=ON` in flash
without re-applying it (`output: boot default OFF ...` is logged); the F103
still restores the saved state exactly as on `main`.

Rev-D has no shift register, so the legacy SR fallbacks now fail explicitly
instead of updating `g_sr_state` without a hardware write:
`srShiftOut16`, `setD9PathEnabled`, `setRangePairEnabled`, `setQ3OnlyEnabled`,
`setQ9OnlyEnabled` and `flashD9Led` return `false` when neither the AW9523
nor a latch pin is available (AW9523 write failures also return `false`).
`CMD:OUTPUT ON` then replies `ERR:OUTPUT ON backend fail` with software state
and saved config unchanged; `CMD:OUTPUT OFF` replies `ERR:OUTPUT OFF backend
fail` but still records OFF. `SRTEST` reports that no latch exists, `QSEQ`
aborts at the first failed step, and `QSTATE` no longer prints cached SR
bits as hardware state. `CMD:GET STATE` reports `CH2=NA` on Rev-D because
the SR cache does not track CH2 there (telemetry `ch2_enabled` keeps using
output state plus measured 3V3 voltage). On the F103 the success path is
unchanged; only AW9523 write failures now return `ERR:` instead of `ACK:`.
The AW9523 P1.0 blink sequence used by `D9FLASH`/`AWHB`
(`src/aw_p10_heartbeat.h`) returns failure on mode-setup, write or restore
errors, always attempts the P1 restore, logs `FAIL P1.0 restore` when it
fails, and prints `heartbeat complete` only on full success. `flashD9Led()`
and `runAwP10Heartbeat()` delegate to `aw_p10::flashD9` /
`aw_p10::runHeartbeatIfPresent` in the same header, so an AW failure is
returned (logged `d9: FAIL aw95xx P1.0 flash sequence`) and never replaced by
the SR fallback. Policy decisions (`src/control_policy.h`) and these
AW wrapper paths (with a fake AW backend) are covered by
`pio test -e native` (`test/`, run in CI).

CALSET parsing, `INADIAG`, the 500 ms telemetry period, and the #134 CrowPanel
transport are unchanged. Only `src/main.cpp` is compiled; `main()` comes from
the Arduino framework and calls `setup()`/`loop()`. Two clean builds gave the
same 66,540-byte image. That image was flashed and startup-checked on
2026-12-08 (see the bench record below).

External flash at boot: `runFlashBringupTest()` runs on every boot and
erases/programs the 4 KB W25Q128 sector at `0x001000` (`FLASH_TEST_ADDR`,
32-byte pattern). Saved configuration is in a separate sector at `0x002000`
(`FLASH_CFG_ADDR`). Boot writes the config sector only when the test passes
and the stored record is missing or invalid (`initPersistentConfigAtBoot`
then saves defaults). Anything else stored in `0x001000–0x001FFF` is lost on
every boot.

Bench procedure for the first flash (run 2026-12-08; results below):

1. Boot with loads disconnected. Record the console boot log, including the
   flash JEDEC/PASS lines, `[CFG] REC ...`, and the output boot line.
2. Software state: from the CrowPanel/UDI link, send normal application
   requests (`CMD:GET OUTPUT`, `CMD:GET STATE`, `CMD:GET CFGREC`) and record
   the `ACK:` replies and telemetry. Do not use `ACK:DIAG` as evidence.
3. AW9523 register readback: on the bench console, run `QSTATE`, which only
   reads P0 config/output (`range: p0=0x.. c0=0x..`). Expect P0.0 and P0.5
   low after boot. Do not use `AWMODE` here: it writes the GPIO/push-pull mode
   registers before printing. There is no read-only P1.0 (indicator) command
   yet; record that as not verified. If `QSTATE` prints `range: FAIL ...`, the
   AW9523 was not reached and there is no register evidence.
4. Measured channel state: with a meter, record CH1 and CH2 output voltages
   and the U2/U4 `~ON/OFF` gate levels. Treat this separately from steps 2–3.
5. Do not use legacy `OUTPUT ON`/`D9ON` as proof of independent channel
   control: they drive only the P1.0 indicator path (#128). Independent CH1/CH2
   control belongs to the per-channel OUTPUT PR.
6. Do not force fault inputs until AW9523 INT routing to PB14 is confirmed
   (see the open items below).

#### Bench record: first F405 flash (2026-12-08)

Image: `f405rg` from `23c5577` (firmware at `a3e212d`), `firmware.bin`
66,540 B, SHA-256
`DB9CE7768D096C6B83B6A5FF8342B90CBD6D8558C42B0E24F6F850075BF49D32`.
Flashed over ST-Link V2 (V2J37S7) with OpenOCD 0.12.0 (xPack, PlatformIO
`tool-openocd` 3.1200.0) using `program <bin> 0x08000000 verify reset exit`:
`Verified OK`. An independent ST-Link readback of the first 66,540 B gave the
same SHA-256. The agent did not run `OUTPUT ON`, `D9ON`, `AWHB`, `D9FLASH`,
forced faults, wiring changes, or CrowPanel flashing (see the operator
`OUTPUT ON` note below).

Before flashing (preserved outside the repo, folder
`_preservation/DSPS-f405-preflash-20261208T0800`):

- The previous image was byte-identical to the 2026-12-04 `f405rg` build
  (SHA-256 `677D77E1…`, 67,252 B). A full 1 MiB internal-flash dump was saved.
  MCU: IDCODE `0x100f6413`, 1024 KB, RDP level 0.
- The core was found debug-halted (PC in `HAL_GetTick` via
  `i2c_master_write`, no fault latched). The CrowPanel had last seen a frame
  about 3.9 days earlier. The read session resumed it; USB CDC stayed hung
  until the reflash re-enumerated it.
- External flash could not be dumped raw. The old image's RAM showed it had
  found no record at its 2026-12-04 boot and saved defaults to `0x002000`
  (`d9=OFF`, both rails gain 1.0 / offset 0). That is the record the new image
  then loaded.

Results:

| Check | Result |
| --- | --- |
| Native USB | Re-enumerated as `0483:5740` (same serial). Observed: a session opened with DTR low got no output, even for `HELP`; a session with DTR asserted got replies to every command. |
| Boot log | Startup lines were printed before the host could open the port and were not captured. Boot results were instead read from RAM over ST-Link: flash test PASS (1 run); config recovery OK with no defaults written (`0x002000` not rewritten); AW9523 initialised; `g_output_enabled=0`. |
| Console (read-only) | `CFGSHOW`: `d9=OFF`, 5V/3V3 gain 1.0 / offset 0. `DIAG`: `diag:fault-awint`, `st f=PASS aw=PASS aht=PASS Vin=11.31 Iin=124.44`. `AWPROBE`: ACK at 0x58. |
| Software state | CrowPanel Setup refresh (08:35): `ACK:OUTPUT OFF`, `ACK:ILIM CH1 2500`, `ACK:ILIM CH2 1500` (RAM defaults). `GET STATE`/`GET CFGREC` (08:54, after the operator's `OUTPUT ON`, see below): `ACK:STATE O=ON D9=ON CH2=NA F=TRIP` and `ACK:CFGREC R=O D=0 S=0`. These replies show config load OK, with no defaults and nothing saved at boot. |
| AW9523 register readback | `QSTATE`: `p0=0x00 c0=0xC0`, so P0.0 (CH1/Q3) and P0.5 (CH2/Q9) are outputs driven low; P0.6/P0.7 are inputs. P1.0 (indicator) has no read-only command and was not verified. |
| Measured channel state | INA3221 only (no meter): `INADIAG` 5V and 3V3 rail bus 0.000 V; telemetry V5/V3 0–8 mV. U2/U4 `~ON/OFF` gate levels were not measured. |
| CrowPanel UART | 13 frames in about 6.5 s (500 ms cadence), 0 frame errors, extended frames; `st=0x30` (both CV, neither enabled). CrowPanel firmware unchanged (`6ddbf19`, #134). |

Historical observation (polarity interpretation corrected in source below):
the image interpreted the AW9523 fault-sum inputs P0.6/P0.7 as active.
The new image sampled them once at boot and sent one
`EVT:FAULT TRIP` (`g_fault_sum_active=1`), so telemetry reports `pf=0x50`
(CH1+CH2 OCP). The previous image reported the same `pf=0x50` and last event
`FAULT TRIP` before the flash. Whether this is a real fault, an idle level, or a
routing artefact belongs with the INT-routing item below; no fault was forced
or cleared.

Source-only correction: Rev-C regulator `FAULT_WARNING_SUM` and
`FAULT_CRITICAL_SUM` reach AW9523 P0.6/P0.7 from INA3221 open-collector,
active-low alert outputs. The previous nonzero-mask test incorrectly treated
HIGH as asserted. Firmware now reports the existing shared summary as clear
only when both inputs are HIGH, and tripped when either is LOW. The existing
shared OCP attribution, validity handling, and interrupt-driven sampling are
unchanged. This does not establish physical idle levels, interrupt delivery,
or assertion/clear behavior on the user-reported Rev-D HAT + Rev-C regulator.
See `docs/firmware-buckets/bucket-3-fault-scope.md`. Channel ON testing remains
blocked until fault behavior is verified; this source change does not add or
change an enable interlock or authorize any hardware operation.

After the startup check (between 08:35 and 08:50), the operator
intentionally sent `OUTPUT ON` twice from the CrowPanel UI; the agent did not
send it. The USART3 RX ring held `CMD:OUTPUT ON\n` twice. Effects:

- Software: `g_output_enabled=1` and RAM `d9_path_enabled=1`.
- Saved config: `applyOutputCommand` calls `savePersistentConfig`, so the
  `0x002000` record very likely now holds `d9=ON`. The sector was not read
  back. On the next F405 boot, `BOOT_FORCES_OUTPUT_OFF` keeps outputs OFF.
- Measured: rails unchanged (INA3221 V5/V3 0–8 mV, `st=0x30`, `pf=0x50`). On
  Rev-D this path drives only the AW P1.0 indicator.

The CrowPanel application never sends `GET STATE`/`GET CFGREC`, and its
console has no raw passthrough. With operator approval, both requests were
injected with OpenOCD:

- The core was halted.
- The script checked that the `SerialU3` RX ring was empty (`rx_head == rx_tail
  == 0`) and that `g_udi_line_len == 0`.
- It wrote `CMD:GET STATE\nCMD:GET CFGREC\n` (29 B) into `_rx_buffer`
  (`0x20001318`), advanced `rx_head` (`0x2000140C`) to 29, and resumed.

The unmodified `pollUdiCommands`/`handleUdiCommandLine` path consumed the bytes
(`rx_tail` = 29) and the replies arrived on the CrowPanel console as
`udi ack: ...`. Frames continued with 0 errors. Evidence:
`postcheck_get_inject_openocd.log`, `inject_udi_get.tcl`,
`postcheck_get_state_cfgrec_crowpanel.log`.

Open items before later PRs:

- The operator reports a four-wire ribbon from regulator J6 to HAT J18, with
  pin 4 on each carrying INT. The repo's current Rev-C schematic instead shows
  a three-pin J6 and routes AW9523 `~INT` only to R43 (10 kΩ pull-up). Treat
  the reported assembly and the conflicting design source separately; neither
  establishes actual interrupt delivery. Without delivery, PB14 can idle high
  and fault changes can remain unsampled.
- AW9523 P1.0 drives a yellow indicator LED only (D15 in the repo schematic,
  called D9 in bench docs). CH2 is P0.5 → Q9 → U4 `~ON/OFF`. Per #128, CH2
  control must not call `setD9PathEnabled`; the indicator needs its own owner
  in the per-channel OUTPUT PR. Operator intent (2026-12-08): D9 is only a
  heartbeat LED, a visual comms indicator for the main board. It is not an
  output-state indicator, so `OUTPUT ON/OFF` should stop driving it and stop
  persisting `d9_path_enabled`.
- PB12 (WS2812B DIN) is left at its reset state (floating input); decide
  whether to hold it low or drive D12/D13 deliberately.

#### Fault observation source reconciliation (2026-12-09)

Channel ON implementation remains on hold. A fresh KiCad 10.0.6 netlist export
of the committed regulator Rev-C schematic and inspection of both PCB sources
show the following; these are design-source observations, not measurements of
the assembled hardware. On 2026-12-10 the operator reported a four-wire ribbon
between regulator J6 and HAT J18, with pin 4 of each used for INT. This is the
reported physical setup, not an assertion that the current sources match it or
that interrupt delivery has been verified.

| Endpoint | Current schematic and PCB source |
|---|---|
| Regulator U5 `~INT` | U5.22 and R43.1 share `Net-(U5-~{INT})`; R43.2 is on `+3.3V Boot`. J6 is a three-pin connector: SDA, SCL, GND. No INT connector pin is present. |
| Rev-D `My_Edits` HAT | J18 has SDA, SCL, GND on pins 1-3; J18.4 `AW9523_INT` connects logically to U1.35/PB14. The PCB contains tracks on that net; this is not physical continuity proof. |
| Regulator fault inputs | The schematic connects the INA3221 warning and critical outputs to U5 P0.6 and P0.7 respectively. The PCB pad nets agree, but the current PCB is incompletely routed. |

The checked-in regulator `.net` is an older 2026-10-07 export: unlike the
current schematic, it includes J6.4 on `AW9523_INT`. It must not be used as
evidence of the current connector. A fresh DRC on the current regulator PCB
reports U5.22 to R43.1 unconnected, R43.2 to the 3.3 V net unconnected, and
missing connections between the INA3221 alerts and U5.12/U5.13. It reports 470
unconnected items overall. The current HAT PCB DRC reports 104 unconnected
items overall; this does not establish either board's physical assembly or
inter-board wiring.

The firmware samples the AW9523 at boot and on the interrupt path, so a
disconnected INT can leave an old CLEAR sample valid indefinitely. Polling
P0.6/P0.7 over the existing I2C bus could observe sustained levels without INT,
but a successful read or an idle CLEAR cannot prove the alert wiring, pull-up,
INA alert configuration or transient detection. The main loop includes
blocking serial reads and diagnostic delays, so it currently supplies no
bounded polling response. A usable polling interlock needs a justified maximum
observation interval and fault-pulse/latching behavior, explicit failed/stale
read and trip response including output-off write failures, and end-to-end
validation. No polling-based authorization or channel ON behavior is added by
this investigation. Existing bench-only direct gate commands remain unsafe for
unapproved use; an ACK is not evidence of rail state.

The operator does not want continuity probing. A pragmatic next observation,
only after approval and with outputs held off, is to capture existing CrowPanel
console `RX` and `UDI_STATUS` without changing firmware or sending output
commands. `RX` reports frame age, errors and protection flags; `UDI_STATUS`
shows event count and last event. An observed `FAULT CLEAR` or clear flags
reflects the last successful sample, not proof of present input levels, INT
delivery or alert operation. The binary frame has no fault-availability bit.
The existing STM32 `QSTATE` reads AW output and configuration registers, not
the fault inputs; `AWPROBE` checks address ACK only. Neither verifies INT.
`GET STATE` reports the cached fault summary as `F=OK`, `TRIP` or `NA`, but the
CrowPanel console does not expose a raw `GET STATE` command. Do not use
`AWMODE` as a read-only check: it writes configuration.

The source now also provides the full-bench STM32 console command `FAULTDIAG`.
It performs a fresh AW P0 read via the existing fault service, reports read
success or failure, P0.6/P0.7, INT before/after, and the last shared event.
Reading P0 acknowledges its interrupt (AW9523B datasheet p. 11); the command
can update the cached fault summary and emit a normal event, but does not write
AW output/configuration registers. The sample does not verify input mode or
physical wiring. An idle reading does not demonstrate a fault transition or
INT delivery. A transient that ends before the sample may be acknowledged
without being seen.

No fault injection, hardware modification, flash, reset or output command is
authorized by this source review. Record any naturally occurring fault events
and timestamps without inducing them. Idle-only observations cannot establish
assert/clear behavior, fault-input wiring or response time; an approved
end-to-end observation method remains outstanding. Keep channel ON held until
the chosen observation mechanism and its response are validated.

#### Fault diagnostic bench observation (2026-12-10)

With the operator's approval and reported outputs off and loads disconnected,
the F405 diagnostic image at `b556b75` was programmed and verified via
ST-Link, then reset. The image was 67,212 bytes, SHA-256
`BC4D8C572DF18CCBCD266C599AA5A935E3557DB36C36250B4DD0BBE276C33EC5`.
Two fresh 1 MiB internal-flash backups matched, SHA-256
`58EC58BEB4BCA506094EA5E9A68A5FF22B5759424C38B5C203E9ADF3B196297A`;
their first 66,876 bytes matched the previously recorded #137 image hash.
The backups are in the fault-diagnostic session's `files` directory. Restore
was not tested; these are not backups of external flash.

On the F405 USB console, `FAULTDIAG` returned `sample=OK`, P0.6 and P0.7
HIGH, `INT_before=LOW`, `INT_after=LOW`, and `last_evt=CLEAR`, including on
two repeated reads. `QSTATE` returned `p0=0x00 c0=0xC0` with Q1/Q2/Q3/Q4/Q5/Q9
all zero. This confirms register readback, not measured output voltages or
working fault transitions. Each diagnostic P0 read acknowledges its interrupt;
the persistent LOW at PB14 does not by itself identify why it is low.

Source inspection also found that `Adafruit_AW9523::begin()` disables all
GPIO interrupts, and the application does not subsequently enable the P0.6
or P0.7 interrupts. The live interrupt-enable registers were not read back.
This is a distinct firmware issue to address before relying on interrupt
delivery; it does not explain the observed PB14 LOW on its own. No fault was
injected or output ON command sent, and channel ON remains held.

The next source-only diagnostic, `INTDIAG`, reads AW9523 interrupt-enable
registers 06H/07H and the MCU INT pin without reading either input register or
writing AW configuration. A zero bit enables its interrupt; P0 bits 6 and 7
are the fault inputs. Each register reports `ERR` independently on read failure.
This command alone does not acknowledge an interrupt, but the normal firmware
loop still reads P0 while PB14 is LOW and may acknowledge a transient. P1
interrupts, if enabled, are acknowledged by reading P1, not P0; do not read P1
solely to clear an unexplained LOW without an approved observation plan.
The register values and MCU pin level cannot establish continuity or identify
what is holding the line LOW. `INTDIAG` is not present in the flashed
`b556b75` image; loading a new image and resetting require specific operator
approval and a current safe setup. Internal-flash backups were recorded above,
but their accessibility and suitability must be checked before any future
flash; restore has not been tested.

#### Software OUTPUT OFF restored (2026-12-08 09:17)

Before further bench work, software OUTPUT OFF was restored from the CrowPanel
console on COM6 (`UDI_OUTPUT OFF`, then `SCREEN SETUP`). No `OUTPUT ON` was sent
and nothing was flashed.

- CrowPanel log: `ACK UDI_OUTPUT OFF` and `udi evt: OUTPUT OFF`, then the Setup
  refresh `udi ack: ILIM CH1 2500` / `ILIM CH2 1500`. No `udi ack: OUTPUT OFF`
  line was captured in the window.
- STM32 RAM over ST-Link (no halt, DHCSR `0x01010001` running):
  `g_output_enabled = 0`, `g_config.d9_path_enabled = 0`.
- Telemetry afterwards: `st=0x30 pf=0x50`, rails 0–8 mV, 0 frame errors.
- The `0x002000` saved record was not read back.

Evidence: `_bench-evidence\DSPS-f405-20261208T0917-output-off\`
(`restore_output_off_crowpanel.log`, `restore_output_off_openocd_ram.log`,
`SHA256SUMS.txt`), outside the repository. The earlier preservation folders
were not modified.

#### CrowPanel bench validation record (#128 / #78, 2026-12-11)

Scope: runsheet Part G (output controls, #128) and Part H (dashboard evidence,
#78) on branch `bench/crowpanel-128-78-evidence` after flashing CrowPanel with
`scripts\guarded-flash.ps1 -Target crowpanel -Action upload -Port COM6`
(guard prechecks passed for ESP32-S3 MAC `80:B5:4E:E2:E4:08`).

Operator correction: G8 is PASS. The earlier mismatch entry came from a wrong
answer during logging; the operator confirmed panel state and meters agreed.
Part G is complete per operator. G9-G11 were operator-accepted but not
individually recorded.

The operator accepted the Part H dashboard for this round based on the
observations below. Missing photos, unconfirmed states, and the unexercised
host error path are evidence gaps, not additional bench work.

| Step | Command / action | Console reply | Meter V | INA V/I | Supply current | Photo | Result |
|---|---|---|---|---|---|---|---|
| G0 | Boot both; watch link chip 30 s | no explicit `udi ack/err/evt` captured | CH1 0.00 V; CH2 0.00 V | not read | 208 mA | `G0-link-live.jpg` | PASS |
| G1 | Boot both; wait for LIVE | none provided | CH1 0.00 V; CH2 0.00 V | not read | 210 mA | `G1-live-off.jpg` | PASS |
| G2 | Main ON-path check; Setup outputs read-only check | none | not read | not read | not read | `G2-main-setup-controls.jpg` | PASS |
| G3 | CH1 Detail: tap ON then CANCEL | none captured | CH1 0.00 V | not read | not read | `G3-ch1-on-cancel.jpg` | PASS |
| G4 | CH1 Detail: ON dialog timeout (10 s) | none | CH1 0.00 V | not read | not read | `G4-ch1-on-timeout.jpg` | PASS |
| G5 | CH1 Detail: confirm TURN ON | `last_ack=OUTPUT CH1=ON CH2=OFF`; `last_evt=OUTPUT CH1 ON`; `udi ack: OUTPUT CH1=ON CH2=OFF` | CH1 5.05 V; CH2 0 V | V5=5048 mV I5=10 mA; V3=0 mV I3=0 mA | 218 mA | `G5-ch1-on.jpg` | PASS |
| G6 | CH2 Detail: confirm TURN ON | `last_ack=OUTPUT CH1=ON CH2=ON`; `last_evt=OUTPUT CH2 ON` | CH1 5.05 V; CH2 3.32 V | V5=5048 mV I5=10 mA; V3=3320 mV I3=304 mA | 0.338 A | `G6-both-on.jpg` | PASS |
| G7 | CH2 Detail: single-tap OFF path | no direct capture at action moment; later status sampled after an extra STOP ALL | CH1 5.05 V; CH2 0 V | not read | 0.218 A | `G7-ch2-off-ch1-on.jpg` | PASS |
| G8 | Main: tap STOP ALL | `last_ack=OUTPUT CH1=OFF CH2=OFF`; `last_evt=OUTPUT OFF`; operator correction confirms panel/meter agreement | CH1 0 V; CH2 0 V | V5=8 mV I5=0 mA; V3=0 mV I3=0 mA | 0.210 A | `G8-main-stop-all.jpg` | PASS |
| G9 | Operator accepted (not individually recorded) | operator accepted | not individually recorded | not individually recorded | not individually recorded | not individually recorded | OPERATOR ACCEPTED |
| G10 | Operator accepted (not individually recorded) | operator accepted | not individually recorded | not individually recorded | not individually recorded | not individually recorded | OPERATOR ACCEPTED |
| G11 | Operator accepted (not individually recorded) | operator accepted | not individually recorded | not individually recorded | not individually recorded | not individually recorded | OPERATOR ACCEPTED |
| H1 | UDI unplugged after boot | none captured | CH1 0 V; CH2 0 V | not read | 0.210 A | not captured | Operator saw STALE with prior readings. Booting without ever receiving telemetry was not established; UNKNOWN not captured. |
| H2 | Plug UDI in; outputs OFF; wait for LIVE | none captured | CH1 0 V; CH2 0 V | not read | 0.21 A | not captured | Operator observed LIVE with outputs OFF. |
| H3 | Turn CH1 and CH2 ON via Part G path | none captured | CH1 5.05 V; CH2 3.32 V | not read | 0.219 A | not captured | Operator observed live readings on both rails. V/I/P accuracy was not fully recorded. |
| H4 | Unplug UDI for >8 s | none captured | CH1 5.05 V; CH2 3.28 V | not read | not read | not captured | Operator saw STALE and retained readings, which the UI is designed to keep dimmed. Dimming, card status, and output `?` text were not confirmed. |
| H5 | DEMO ON/OFF check | not run | not read | not read | not read | not captured | NOT CAPTURED (operator skipped). |
| H6 | Fault/trip capture (OVP/OCP/OTP) | not run | not read | not read | not read | not captured | NOT CAPTURED (operator skipped). |
| H7 | CH1 ON at steady load; edit CH1 limit and apply | none captured | CH1 5.02 V; CH2 3.28 V | not read | 0.481 A | not captured | Operator saw the CH1 limit readout update to 0.35 A. Unchanged V/I was not independently recorded. |
| H8 | Console: `UDI_ILIM CH1 5000` | `ERR UDI_ILIM: not sent: above channel maximum` | not read | not read | not read | not captured | Expected local rejection; no command sent to the host. Host ERR handling and the unchanged card value were not confirmed. |
| H9 | Touch navigation across Main/Detail/Setup/Graph/Settings | none captured | not read | not read | not read | not captured | Operator reported navigation worked with no clipping seen. |

### Telemetry validity contract (`firmware/truthful-telemetry`)

The STM32 no longer publishes made-up readings. Before this change, a failed
INA3221 read sent 5.000 V / 500 mA (CH1) and 3.300 V / 320 mA (CH2). A missing
AHT20 sample sent 31 C, and a failed periodic AHT20 read kept the old sample
forever. CV, OVP, thermal-warning and OTP bits were then derived from those
substitutes.

The 17-byte `'T'` frame, `LEN`, CRC8, the 500 ms cadence and the UART mapping are
unchanged. Unavailable values use in-band sentinels in the existing fields:

| Field | Unavailable | Valid range sent |
| --- | --- | --- |
| `v5_mV`, `v3v3_mV` (u16) | `0xFFFF` | 0–65534 (negative calibrated values read 0) |
| `i5_mA`, `i3v3_mA` (i16) | `-32768` (`0x8000`) | -32767–32767; out of range or NaN is unavailable, not clamped |
| `temp_C` (u8) | `0xFF` | 0–125; AHT20 sample older than 125 s is unavailable |

Derived bits require real readings: CH1/CH2 enabled and OVP need a valid
voltage, CV needs a valid current, and thermal-warning and OTP need a valid
temperature. A missing sensor never asserts them. OCP still comes from the
fault-sum path and is unchanged. The STM32 output backend and ILIM behaviour are unchanged.

Sources: `stm32-bluepill-bringup/src/telemetry_encode.h` (encoder) and
`crowpanel-43-bringup/src/telemetry_validity.h` (decoder); the two must match.

CrowPanel display:

- A rail with an unavailable V or I shows `---` and the status `SENSOR N/A`.
  This is distinct from `NO DATA` (no frame field) and `STALE` (no new frames).
  TRIP still takes priority.
- The top bar shows `UNIT TEMP N/A`.
- Trend charts, window min/max and the Settings DataSet window skip unavailable
  samples or show gaps.
- `LOG_DUMP_CSV` leaves both cells of an unavailable pair empty.
  `tools/dump_log_csv.py` accepts empty pairs and rejects half-empty pairs.
- The console `rx` line prints `N/A`.
- Demo mode is unchanged and still labelled.
- Shared OUTPUT button (superseded by #128 per-channel control; see the output
  control section of `docs/display-project/crowpanel-screens-tracker.md`): an enabled bit proves ON, but zero enabled bits prove
  OFF only when both rails carry real V and I readings (the host clears the
  bits when a voltage is unavailable). Otherwise the button shows `OUTPUT ?` /
  `unknown - tap = OFF`: a deliberate OUTPUT OFF can still be sent over a live
  link, and ON is not offered. An open ON dialog closes with
  `OUTPUT ON cancelled - output state unknown` if a later frame loses a reading,
  and `TURN ON` re-checks link and state before sending.
- Fault row (Graph and Micro screens): reported trips are always listed. When a
  rail voltage or the temperature is unavailable, the suppressed OVP/OTP bits are
  not read as clear: the row shows `NO TRIPS REPORTED - N/A: CH1 OVP CH2 OVP OTP`
  (amber), or appends `N/A: ...` after the listed trips. `NO FAULTS` appears only
  when every observation is present. `NO TELEMETRY`, `LINK STALE`, `DEMO DATA` and
  legacy-frame texts are unchanged.

STM32 console: `logHealthSummary()` (`DIAG` and the 60 s summary) uses the same
125 s AHT20 freshness policy as telemetry (`telemetry_encode::ahtHealth`). A fresh
sample prints `aht=PASS` with T/RH; an expired sample prints `aht=STALE` without
T/RH; no sample prints `aht=N/A` (was `aht=HOLD`). The next successful read
returns to `aht=PASS`.

Output control and ILIM behaviour are unchanged on the STM32; only the CrowPanel's
decision of when to offer ON changed.

Compatibility: CrowPanel firmware without this change would show sentinels as
65.535 V / -32.768 A / 255 C rather than nominal-looking values. Flash both ends
together.

Tests:

- `stm32-bluepill-bringup/test/test_telemetry_encode` (Unity, `pio test -e native`, run in CI).
- `crowpanel-43-bringup/src/telemetry_validity_checks.h`: build-time `static_assert`s,
  following `ilim_core_checks.h`.
- `crowpanel-43-bringup/tools/tests` (CSV validator).

Bench status: not flashed. Display of the unavailable states has not been
observed on hardware.

This was built by reading the actual firmware source in all four targets
(not just the design docs), so the status column reflects what the code
does today, not what a doc says it should do.

## Firmware scope buckets (Rev-C aligned)

This section is the control surface for firmware scope. Issues and PRs are
implementation artifacts under these buckets; they do not define scope on
their own.

- Pin/net contract conformance
- Rail control behavior (5V / 3V3 / CH3)
- Fault handling based on actual routed signals
- Telemetry and display-link contract
- Config/persistence/calibration
- Bring-up diagnostics and recovery paths

For every bucket, keep all four fields explicit:
- **In scope now**
- **Out of scope / blocked by hardware**
- **Exit criteria** (bench-measurable outcomes, not code task completion)
- **Evidence required** (logs, captures, and bench test steps)

This closes the gap between "tickets closed" and "current hardware proven."

## The four firmware targets

| Target | Path | MCU | Role |
|---|---|---|---|
| HAT reference implementation (legacy) | `src/rev1/main.cpp` (`env:esp32dev`) | ESP32 (generic dev board) | Mature prototype of measurement/control logic. Wrong MCU for the current board — being superseded by STM32 — but it's the most complete implementation of several features and is the porting source for them. |
| Legacy HAT bench reference | `stm32-bluepill-bringup/` (`env:bluepill_f103c8`, `env:bluepill_f103c8_bench`) | STM32F103C8T6 "Blue Pill" | Compact and full-bench profiles are build-verified references; F103 optimization is not the next milestone. |
| Rev-D F405 firmware target | `stm32-bluepill-bringup/` (`env:f405rg`) | STM32F405RGT6 | Startup/pin-alignment work is recorded in #135. The main image was flashed and startup-checked; later legacy `OUTPUT ON` changed software state and the P1.0 indicator path, not independently verified channel control. Not rail-control/protection qualified. |
| Front-panel display, primary path | `crowpanel-43-bringup/` | ESP32-S3 (CrowPanel Advance 4.3") | Active development target for the display. Furthest along of the display paths. |
| Front-panel display, secondary path | `src/rev1/display_main.cpp` (`env:display_board`) | ESP32-C6 (custom board) | Paused. Still at raw hardware bring-up (byte-swap/DC-invert diagnostics), predates the UDI UART standard. |

## Rev-C firmware scope buckets (hardware-aligned)

Use these buckets as the planning unit. Issues and PRs are implementation
artifacts under a bucket, not the scope definition themselves.

### Bucket 1: Pin/net contract conformance

| Item | Definition |
|---|---|
| In scope now | Keep STM32 firmware pin constants aligned with current Rev-C routed nets; keep explicit "not routed" handling for unavailable nets (for example `PIN_FAULT_CRITICAL_SUM = -1`). |
| Out of scope now | Inventing virtual mappings to unrouted hardware, or documenting speculative pin assignments not present in current netlist. |
| Exit criteria | 1) `docs/STM32_BLUEPILL_PIN_TABLE.md` status is accurate for every active STM32 signal. 2) `stm32-bluepill-bringup/src/main.cpp` pin constants match that table. 3) Any unrouted signal is represented explicitly in code and does not attempt GPIO reads/writes. |
| Required evidence | PR includes netlist references (`hardware/kicad/dsp-regulator-hat-rev-c/*.net`), firmware line references, and updated pin-table rows. |
| Base artifacts | `docs/STM32_BLUEPILL_PIN_TABLE.md`, `docs/GPIO_PINOUT.md`, `hardware/kicad/dsp-regulator-hat-rev-c/DSP-Regulator-HAT-RevC.net`, `stm32-bluepill-bringup/src/main.cpp` |

### Bucket 2: Rail-control behavior (5V/3V3/CH3)

| Item | Definition |
|---|---|
| In scope now | Deterministic boot-safe output states, correct ISET output control on `PA0/PA1/PA2`, and validated enable/disable behavior through actual control path hardware. |
| Out of scope now | New rail architecture redesign and unrelated regulator-board feature expansion. |
| Exit criteria | 1) Power-on defaults leave outputs in safe inactive state until firmware enables paths. 2) Rail enable/disable commands act on intended rail only. 3) Bench checks confirm expected gate/control transitions per rail. |
| Required evidence | Bench procedure + observed results attached in PR (scope captures, logs, or measured rail state table). |
| Base artifacts | `docs/firmware-buckets/bucket-2-rail-control-scope.md`, `stm32-bluepill-bringup/src/main.cpp`, `src/rev1/main.cpp` (reference behavior), Rev-C HAT netlist |

### Bucket 3: Fault handling based on actual routed signals

| Item | Definition |
|---|---|
| In scope now | Replace placeholder status/protection bytes with real bits only for signals that actually exist in Rev-C; explicitly mark unavailable fault sources as unavailable. Scope/control artifact: `docs/firmware-buckets/bucket-3-fault-scope.md`. |
| Out of scope now | Claiming OVP/OCP/OTP coverage not backed by routed net + firmware read path. |
| Exit criteria | 1) `status` and `protection_flags` are computed from real runtime state (not constants). 2) Each reported fault bit maps to a documented source and polarity. 3) Unavailable signals are represented as "not observed on this revision" rather than fake values. |
| Required evidence | Follow `docs/firmware-buckets/bucket-3-fault-scope.md`: include bit-source map, B3-S0..B3-S7 worksheet results, and asserted/cleared proof logs/captures for every claimed fault class. |
| Base artifacts | `docs/firmware-buckets/bucket-3-fault-scope.md`, `stm32-bluepill-bringup/src/main.cpp`, `docs/FIRMWARE_DEVELOPMENT_PLAN.md` feature table, `docs/STM32_BLUEPILL_PIN_TABLE.md` |

### Bucket 4: Telemetry and display-link contract

| Item | Definition |
|---|---|
| In scope now | Keep STM32 telemetry frame and CrowPanel parser/UI bindings synchronized with `CMD:`/`ACK:`/`ERR:`/`EVT:` behavior and binary frame schema used today. |
| Out of scope now | New protocol families or incompatible framing changes without migration plan. |
| Exit criteria | 1) End-to-end telemetry frame parse passes on bench. 2) Setup-screen controls round-trip through command channel (read, edit, write, ACK/ERR handling). 3) Protocol docs stay aligned with shipped behavior. |
| Required evidence | Host/display serial logs for at least one successful command round-trip and one error case; UI behavior notes. |
| Base artifacts | `docs/firmware-buckets/bucket-4-telemetry-display-scope.md`, `stm32-bluepill-bringup/src/main.cpp`, `crowpanel-43-bringup/src/disp_link_slave.*`, `crowpanel-43-bringup/src/main.cpp`, `docs/DISPLAY_INTERFACE_STANDARD.md` |

### Bucket 5: Config/persistence/calibration

| Item | Definition |
|---|---|
| In scope now | Versioned load/save/reset/erase config flow on STM32 external flash, calibration coefficient persistence, safe defaults on missing/corrupt config. |
| Out of scope now | Broad data-model redesign without migration handling. |
| Exit criteria | 1) Cold boot restores expected persisted values. 2) Reset-to-defaults path is deterministic. 3) Version mismatch/corruption path recovers safely and logs reason. |
| Required evidence | Before/after persistence logs and one intentional invalid-config recovery run. |
| Base artifacts | `docs/firmware-buckets/bucket-5-config-persistence-scope.md`, `stm32-bluepill-bringup/src/main.cpp`, `src/rev1/main.cpp` (reference), W25Q128 handling paths |

### Bucket 6: Bring-up diagnostics and recovery paths

| Item | Definition |
|---|---|
| In scope now | Boot diagnostics, explicit warnings for unavailable hardware contracts, and operator-visible recovery hints for common bring-up failure modes. |
| Out of scope now | Silent fallback behavior that hides hardware/contract problems. |
| Exit criteria | 1) Startup log clearly states target revision assumptions and unavailable paths. 2) Major initialization failures produce actionable messages. 3) Bench operator can distinguish wiring/contract fault from firmware crash using logs alone. |
| Required evidence | Boot log snippets covering normal boot and at least one induced failure path. |
| Base artifacts | `docs/firmware-buckets/bucket-6-bringup-recovery-scope.md`, `stm32-bluepill-bringup/src/main.cpp`, PR logs/screenshots, this plan doc |

## Bucket execution model (same going forward)

This is the standard process for future firmware work in this repo:

1. Pick a bucket first, then define/update issues under that bucket.
2. Every firmware PR must name its primary bucket in the PR summary.
3. Every firmware PR must include bucket exit-criteria evidence (or explicitly
   mark which criteria remain open and why).
4. Update this plan's feature inventory status in the same PR when behavior
   changes.
5. If hardware routing changes, update `docs/STM32_BLUEPILL_PIN_TABLE.md`
   before merging firmware behavior that depends on those new routes.

## Known issue mapping (bucket-owned implementation artifacts)

Map every known issue to a primary bucket before execution. If an issue spans
multiple buckets, keep one primary owner bucket and list the dependency in the
PR description.

| Issue | Primary bucket | Scope disposition |
|---|---|---|
| #30 Reconcile full STM32 pin contract across hardware, firmware, and docs | Bucket 1 | In scope now |
| #29 Reconcile fan pin mapping across schematic, docs, and firmware plan | Bucket 1 | In scope now |
| #28 Develop the cooling controls | Bucket 2 | In scope now |
| #37 ESP32 startup test | Bucket 6 | In scope now (bring-up evidence feed) |
| #39 I2C startup test | Bucket 6 | In scope now (bring-up evidence feed) |
| #14 Port/redesign current-limit modes to STM32 | Bucket 3 | In scope now |
| #31 Milestone A fan control driver foundation | Bucket 3 | In scope now |
| #32 Milestone B fan startup self-test | Bucket 3 | In scope now |
| #34 Milestone D fail-safe policy + telemetry/UDI integration | Bucket 3 | In scope now |
| #36 Fan-control milestone tracker | Bucket 3 | In scope now |
| #26 CrowPanel display screens | Bucket 4 | In scope now |
| #76 FNIRSI-inspired fixed-rail visual specification | Bucket 4 | In scope now; user wireframe approval before LVGL implementation |
| #78 Dual-rail instrument dashboard | Bucket 4 | **Closed; accepted for this round.** PR #142 records operator acceptance of the dashboard and the Part H evidence gaps (2026-12-11). This does not establish current-limit regulation or protection behavior. |
| #77 Fixed-rail current-limiting / CV-CC status validation | Bucket 3 | **Closed for now; source review complete.** PR #143 reserves the STM32 CV bits at 0: the LM2596 rails have no user-setpoint CC loop and `ILIM CH1/CH2` is a RAM threshold that actuates nothing. OCP bits mirror one shared AW9523 P0.6/P0.7 fault summary on both channels. Hardware current-limit and per-channel OCP behavior remain unverified; prior source-review blockers include D17/D20 population/orientation, POT1–4 thresholds, trip/clear evidence, and a firmware-readable per-channel fault source. No further #77 bench work is currently scheduled. |
| #74 / #75 Touch-only Setup interaction and visual clarity | Bucket 4 | #71 closed unmerged. Iset slider + numeric-keypad editor implemented on `display/touch-current-limit-editor` (display-side, existing `ILIM`/`GET ILIM`; no voltage editor or manual CV/CC selector): build-verified, NOT bench-tested; Setup keeps its own screen but shares the editor's tracked write. Other #75 Setup-affordance items stay open |
| #73 VSET / recovery-MODE request | Bucket 4 | VSET is not required by the fixed-rail UI plan; re-scope before execution. Recovery modes remain separate under #14 |
| #40 CrowPanel startup test | Bucket 4 | In scope now |
| #38 SPI memory test | Bucket 5 | In scope now |
| #27 Bootup log and testing | Bucket 6 | In scope now |
| #101 STM32F103C8 flash headroom and size budget | Bucket 6 | Completed by merged PR #115. Compact/full-bench F103 profiles and CI image budgets remain available as reference; compact-image bench validation is not the next milestone after the user selected the F405 transition. |
| #33 Milestone C AHT20 fan curve | Bucket 6 | In scope now (diagnostics + validation evidence) |
| #35 Milestone E bench fan-validation evidence capture | Bucket 6 | In scope now |
| #25 Add OTA and Wi-Fi | Bucket 5 | Out of scope for Rev-C bench bring-up unless explicitly re-scoped |
| #102 HAT controller upgrade | Evaluation close-out; hardware-first implementation under #126 | October 15 user decisions select bare F405RG plus the actual Teyleten Robot ESP32-C3 SuperMini, native F405 USB CDC replacing CH340, independent ST-Link recovery, and a custom F405 loader over UART4 (PC10 TX to GPIO0 RX; PC11 RX from GPIO1 TX). PB6/PB7/PD2 are spare C3 GPIO5/6/7 links; PC0/PC1 reset/boot controls are not required. Earlier USB-deferred/bare-MINI-1U and application-only UART proposals are superseded. Current firmware pin/loader alignment is not implemented by this documentation; the user's manual schematic and reported evidence need preservation/review. #126 tracks electrical/footprint qualification, loader/firmware, PCB/DRC, and bench gates; #125 tracks existing-indicator policy. See `docs/HAT_CONTROLLER_EVALUATION.md`. |
| #17 Milestone 4 custom panel UDI+LVGL rewrite | Bucket 4 | Out of scope now (secondary/paused path) |
| #3 STM32 HardwareSerial compile mismatch (closed) | Bucket 1 | Regression watch: reopen/new issue if compile break reappears |

## Six bucket scoping PRs (documentation-first, bench execution prep)

These PRs are scoping/control PRs only. Do not mix in firmware behavior
expansion until the scoping PR for the relevant bucket is merged.

PRs #51-#55 merged into `phil-cia-firmware-scope-buckets-alignment` after
the base PR #50 had already merged to main. The P1 branch review recovers
the missing Bucket 4-6 documents here, updated for current source mismatches,
the fixed-rail display, and existing recovery commands. Bucket 3 keeps the
newer scope, runbook, and evidence restored by #114, with the recovered
source-reconciliation constraints added separately. Bucket 2 keeps its newer
scope and bench evidence unchanged. This recovery introduces no firmware
behavior and does not close any bench exit criterion.

| Priority | Bucket | Planned branch | PR scope | Required artifacts in PR description |
|---|---|---|---|---|
| 1 | Bucket 1 | `docs/firmware-bucket-1-pin-net-scope` | Contract tables, net ownership, and unrouted-signal policy | Netlist refs + pin-table diff + explicit unrouted list |
| 2 | Bucket 6 | `docs/firmware-bucket-6-bringup-recovery-scope` | Startup diagnostics, failure taxonomy, operator recovery expectations | Normal boot + induced-failure logs and recovery steps |
| 3 | Bucket 4 | `docs/firmware-bucket-4-telemetry-display-scope` | Command/telemetry contract limits and evidence matrix | Host/display command round-trip logs with one error case |
| 4 | Bucket 2 | `docs/firmware-bucket-2-rail-control-scope` | Rail enable/disable behavior boundaries and safe-state expectations | Bench state table + rail transition captures |
| 5 | Bucket 3 | `docs/firmware-bucket-3-fault-scope` | Fault-bit ownership tied to routed signals only | `docs/firmware-buckets/bucket-3-fault-scope.md` worksheet (B3-S0..B3-S7), bit-source map, and assert/clear evidence with claim separation |
| 6 | Bucket 5 | `docs/firmware-bucket-5-config-persistence-scope` | Persistence/calibration ownership, corruption behavior, reset semantics | Cold-boot persistence log + invalid-config recovery log |

## Feature inventory

| Feature | Status | Where | Notes |
|---|---|---|---|
| Rail V/I telemetry read (INA3221) | ✅ Done | `stm32-bluepill-bringup/src/main.cpp` | Real hardware reads for +5V and +3.3V rails. |
| Extended UART telemetry frame, STM32 → display | ✅ Implemented both ends | `stm32-bluepill-bringup/src/main.cpp` (`publishTelemetry`) + `crowpanel-43-bringup/src/disp_link_slave.cpp` (`parseFrame`) | Frame layouts match on both ends and STM32 target now builds. Bench end-to-end capture remains required for bucket exit evidence. |
| CrowPanel LVGL UI skeleton (Splash/Setup/Main/Graph/Settings) | ✅ Done | `crowpanel-43-bringup/src/main.cpp` | All five screens exist and navigate. |
| CrowPanel Main/Graph screens bound to live telemetry | ⚠️ Implemented; accepted for this round | `crowpanel-43-bringup/src/main.cpp` | Graph screen: strip-recorder Graph (D5a/D5b merged: PSRAM history, four pens, feed rate, pause, pen show/hide) plus per-channel Micro view (D5c, `phil-cia-crowpanel-strip-recorder-microview`: Detail/Graph entry, separate V/I bands and axes, autoscale with hysteresis; builds and was flashed and user-reviewed as good enough for this iteration; individual checks are not itemised, see the screens tracker). Main is the fixed-rail dashboard (CH1 +5 V / CH2 +3.3 V cards, per-rail confirmed `I LIMIT`, status that never asserts CC, `STOP ALL` with host-reported `CH1/CH2 ON|OFF|?` summary; per-channel ON (two-step confirm) / OFF on Detail per #128). Operator acceptance of the dashboard and controls is recorded in PR #142; see the screens tracker for Part G/H evidence limits. Acceptance does not validate user-setpoint current regulation or OCP. A demo generator (labelled DEMO, centered on 5 V / 3.3 V) remains for use without an STM32. |
| Fault/status reporting (OVP/OCP/OTP, output-enable, CV/CC) | ⚠️ Runtime-derived, AW9523-interrupt sourced; Bucket 3 evidence pending | `stm32-bluepill-bringup/src/main.cpp` (telemetry publish path) | `status` and `protection_flags` are computed from live state (channel enable, OVP thresholds, thermal warn/OTP). CV status bits are always 0 (#77: no hardware CV/CC source); both OCP bits carry the same shared AW9523 fault summary. Rev-C fault path uses AW9523 input + `AW9523_INT` (`PB7`) to signal MCU fault handling; direct STM32 `FAULT_CRITICAL_SUM` GPIO remains disabled (`PIN_FAULT_CRITICAL_SUM = -1`). Bucket 3 remains evidence-pending until B3-S2/B3-S3/B3-S4/B3-S5 assert+clear artifacts are attached in `docs/firmware-buckets/bucket-3-fault-scope.md`. |
| Fan control + tach contract (Rev-C) | ⚠️ Hardware control path only, no tach net | `hardware/kicad/dsp-regulator-hat-rev-c/DSP-Regulator-HAT-RevC.net` + `docs/STM32_BLUEPILL_PIN_TABLE.md` | Current Rev-C J7 is a 2-pin fan control connector and does not expose a dedicated tach signal. Treat fan as open-loop for this revision unless hardware adds a tach net. Draft behavior spec (curve, ramp limits, fail-safe, bench criteria): `docs/FAN_CONTROL_DEFINITION.md` (issue #28). |
| Rail auto-range (low/high shunt path) | ⚠️ Reference only, not ported | `src/rev1/main.cpp` | Exists and works on the legacy ESP32 firmware. Needs a design decision before porting (see Milestone 3). |
| Per-rail calibration + persistent config storage | ✅ STM32 persistence + explicit recovery reason surface | `src/rev1/main.cpp` (`Preferences`/NVS) + `stm32-bluepill-bringup/src/main.cpp` (W25Q128) | STM32 now has versioned external-flash config load/save/reset/erase wiring, persisted per-rail calibration coefficients/default D9 path state, deterministic boot recovery summary (`[CFG] REC r=<code> d=<0|1> s=<0|1>`), and additive `CMD:GET CFGREC` reason-code readback (`O/F/N/V/L/C/G` for OK/Flash/NoSig/Version/Length/CRC/Gain). |
| Current-limit operating modes (LATCH/HICCUP/MONITOR) | ⚠️ Reference only, not ported | `src/rev1/main.cpp` | HAT Rev-C implements OCP trip in hardware (dual INA2180A2 + TLV1702 comparators per README), so this isn't a straight port — firmware's job becomes reading/latching a hardware trip, not computing one. Needs a design pass, not a copy-paste. |
| CrowPanel Setup screen parameter editing | ⚠️ Partially implemented | `crowpanel-43-bringup/src/main.cpp` | Setup now binds real host values for Output Enable and CH1/CH2 current limits (`CMD:GET ...` read on entry, `CMD:OUTPUT`/`CMD:ILIM` write on apply). The select/edit/commit flow now follows encoder semantics (rotate/press/long-press), currently mapped to Setup controls and `SETUP_ENC` serial commands for bring-up validation. Its ILIM commit now goes through the same tracked, serialized write as the Iset editor (zero writes blocked). |
| CrowPanel Iset slider/keypad editor (#74/#75, Bucket 4) | ⚠️ Build-verified; NOT bench-tested | `crowpanel-43-bringup/src/main.cpp`, `ilim_core.h`, `ilim_core_checks.h`, `disp_link_slave.*` | Detail > tap Iset opens a modal (slider step 10 mA, exact keypad 1 mA, zero writes blocked, host range CH1 0..3000 / CH2 0..2000 mA). Apply sends one `ILIM CHn <mA>`; only a matching ACK/EVT (or a readback after timeout/link loss) confirms it. `disp_link_slave` now queues every ACK/ERR/EVT line (FIFO, drop counter) instead of last-line-wins. Pure parse/state logic is verified by `static_assert` at build time. Limit is a RAM value in the STM32 (not persisted, no hardware ISET path); see the screens tracker. |
| CrowPanel Settings screen submenus | ✅ Done | `crowpanel-43-bringup/src/main.cpp` | Settings now has working System/DataSet/About submenus with live fields and interactions: System (language, brightness, volume, theme), DataSet (preset group M1–M6), About (model/build/uptime), plus touch navigation and `SETTINGS_ENC` rotate/press/long-press support for deterministic bring-up testing. |
| Display → host command channel (`CMD:`/`ACK:`/`ERR:`/`EVT:`) | ⚠️ Expanded and in use | `stm32-bluepill-bringup/src/main.cpp` + `crowpanel-43-bringup/src/disp_link_slave.*` + `crowpanel-43-bringup/src/main.cpp` | Parser/framing is now wired to Setup UI flow: `OUTPUT`/`ILIM` write commands plus `GET OUTPUT`, `GET ILIM CH1|CH2`, `GET STATE`, and additive `GET CFGREC` readback commands with ACK/ERR/EVT parsing on the display. Fault transitions now emit immediate `EVT:FAULT TRIP` / `EVT:FAULT CLEAR` from the AW9523 interrupt path. Bench validation remains open. |
| Bring-up diagnostics + recovery hints (Bucket 6) | ⚠️ In progress | `stm32-bluepill-bringup/src/main.cpp` | Startup and manual `DIAG` now emit compact contract/health snapshots (including Rev-C AW9523 fault-path mode) for repeatable bench log capture; richer recovery-path coverage remains open for follow-on work. |
| Custom front-panel board (ESP32-C6) UDI + LVGL rewrite | ❌ Not started | `src/rev1/display_main.cpp` | Paused/secondary path. Needs the Phase 3 rewrite described in `docs/display-project/README.md` before it reaches parity with CrowPanel. |
| STM32F405 active controller target | ✅ Active target; F405 startup and first-light work recorded | `stm32-bluepill-bringup/` (`f405rg`) | The F405 is the sole active controller target. Its Rev-D pin alignment is recorded in PR #135; per-channel control, loaded rail operation, and calibrated telemetry are recorded in the later bench sections. Remaining implementation and release gates are tracked under #126. F103/Blue Pill profiles and their CI size checks are retained as legacy references only, not as active targets for planning or validation. |
| CrowPanel host link transport (#93, Bucket 4) | ✅ Implemented; user-reported repeated powered/connected uploads | `crowpanel-43-bringup/src/disp_link_slave.cpp` (`DISP_LINK_SLAVE_USE_UART0 = 0`) | Default moved to UART1 (IO19/IO20) so the Blue Pill no longer shares UART0 with the CH340K programmer; requires the split-connector cable and K1 setting in `docs/DISPLAY_INTERFACE_STANDARD.md`. Current closeout evidence is user-reported repeated guarded uploads with CrowPanel + Blue Pill both connected and powered. Structured stress checks (wrong-target rejection, reset/recovery combinations, and explicit UART1 ACK/ERR round-trip capture) are still open follow-up evidence, not pass criteria for this closure. |

## Milestones and branches

For the active FNIRSI-inspired CrowPanel visual improvement sequence and
VS Code Copilot prompts, use
[`docs/display-project/crowpanel-screens-tracker.md`](display-project/crowpanel-screens-tracker.md).
This extends existing display milestones without restarting them. CH1/CH2
voltage stays fixed, current limits are editable, output enable is shared,
and CV/CC is automatic status only if validated; it is not a synonym for
LATCH/HICCUP/MONITOR fault-recovery policy.

Work in this order — each milestone unblocks the next. Branch names follow
`docs/SYSTEM_DEVELOPMENT_WORKFLOW.md`'s `firmware/<topic>` / `display/<topic>`
convention. Open the branch when you actually start the work, not before.

### Milestone 0 — Unblock the STM32 build (completed)
- `firmware/stm32-fix-hardwareserial` — done: STM32 target compiles again, so downstream milestones are no longer blocked on issue #3.

### Milestone 1 — Make the telemetry loop real end-to-end
- `firmware/stm32-fault-status-bits` — in progress: `status`/`protection_flags` now use real runtime values (output-enable, CV/CC, OVP, thermal warn/OTP). OCP/fault path is AW9523-input + `AW9523_INT` driven on Rev-C (non-polled), with direct STM32 `FAULT_CRITICAL_SUM` GPIO intentionally disabled.
- `firmware/stm32-persistent-config` — port the calibration/threshold/config storage pattern from `src/rev1/main.cpp` (Preferences/NVS) onto STM32, using the already-bring-up-tested W25Q128 external flash (or STM32 internal flash emulation as a fallback).

### Milestone 2 — Close the loop: let the display control the HAT
- `firmware/udi-command-channel` — implement the `CMD:`/`ACK:`/`ERR:`/`EVT:` framing from `docs/DISPLAY_INTERFACE_STANDARD.md` on both ends. Start with the two actions already drawn in the UI: output enable/disable and current-limit set.
- `display/crowpanel-setup-screen-binding` — wire the Setup screen's fields to real config values: read on entry, edit via encoder, write back over the new command channel.
- `display/crowpanel-settings-submenus` — implement working System/DataSet/About submenus.

### Milestone 3 — Auto-range and current-limit modes (design pass first)
- `firmware/stm32-current-limit-modes` — after confirming how Rev-C's hardware OCP comparators actually behave on the bench, port or redesign the LATCH/HICCUP/MONITOR handling from the ESP32 reference onto STM32. Do this after Milestone 1, since it depends on real fault-bit reporting existing first.

### Milestone 4 — Secondary display path (do last, only if bench results say it's needed)
- `display/custom-panel-udi-port` — Phase 3 rewrite of the ESP32-C6 custom board firmware to LVGL + UDI UART, per `docs/display-project/README.md`. Paused by design; revisit only if the CrowPanel path stalls.

## Definition of done per item

Same checklist as `docs/SYSTEM_DEVELOPMENT_WORKFLOW.md`, plus for firmware
specifically:
- [ ] Builds via the CI PlatformIO check for the affected environment(s).
- [ ] Bench-verified on real hardware where hardware is available, stated
      explicitly true/false in the PR — don't leave it implied.
- [ ] This doc's feature inventory table updated to reflect the new status.
