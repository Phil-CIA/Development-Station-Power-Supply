# Development-Station-Power-Supply

Integrated hardware and firmware repository for the development-station bench supply, its control electronics, front-panel display path, and supporting boards.

## What this repo actually contains

This is the active working repo for the full bench-supply platform, not just a single firmware target. It currently includes:

- ESP32 control firmware
- DSP regulator board design
- DSP regulator HAT / measurement-control board design
- original front-panel display board files
- USB hub board files and next-iter reference cleanup
- bring-up notes, pin maps, and display evaluation references

## Now / Next / Parked (2026-12-12)

Start here. Detailed evidence limits are in the sections below and in
`docs/FIRMWARE_DEVELOPMENT_PLAN.md`.

**Done — first light on Rev-D (2026-12-10):** per-channel `OUTPUT CH1|CH2
ON|OFF` / `STOP ALL` switch both rails from the F405; both hold under 10 Ω
with the bench limit at ~1.3 A (the earlier dropout was the ~300 mA limit);
calibrated telemetry current matches a series ammeter within 1% (CH1
`ig5=0.74194`, CH2 `ig3=0.70602`). Details: F405 bench record in
`docs/FIRMWARE_DEVELOPMENT_PLAN.md`, steps in
[docs/REVD_FIRST_LIGHT_RUNSHEET.md](docs/REVD_FIRST_LIGHT_RUNSHEET.md).

**Done for this round — CrowPanel controls/dashboard (#128/#78):** PR #141
implemented per-channel controls; the operator accepted Parts G/H on
2026-12-11 and PR #142 recorded the acceptance and evidence gaps. Issues #128
and #78 are closed. PR #143 corrected unsupported CV telemetry; #77 is closed
for now. These closures do not prove user-setpoint current regulation or
hardware OCP behavior. The remaining limits are recorded in the firmware plan
and CrowPanel tracker; no further Part G/H tests are currently scheduled.

**Active controller target:** STM32F405 (`f405rg`) on Rev-D. F103/Blue Pill
profiles remain in the repository as legacy reference configurations, not
active targets for implementation, planning, or validation.

**Next — Rev-D transition gates (#126):** continue the remaining source,
firmware, electrical, loader, PCB and release-gate work. The operator reports
the Rev-D PCB has been ordered and the SuperMini footprint is complete; those
reports do not close the other #126 gates. Select any bench work separately;
this roadmap update does not request or imply new physical tests.

**In progress — existing LED annunciation (#125):** the F405 firmware now
assigns the two HAT RGB pixels to the confirmed CH1/CH2 command states and
flashes regulator-board D15 after successful AW9523 communication. D15 was
visually observed flashing after an AW9523 sample on 2026-12-14. Only the
SuperMini onboard Wi-Fi LED indications remain untested. D15 is the regulator
AW9523 communication heartbeat, not a Wi-Fi indicator; #125 acceptance is
pending the SuperMini Wi-Fi LED check. This adds no hardware and does not claim
measured terminal voltage.

**Parked** (label `parked`): fan control (#31–#36), startup self-tests
(#37–#40), WiFi clock (#82), next hardware revision (#95), spare-ADC rails
(#122). VSET/MODE (#73) is not part of the fixed-rail plan unless explicitly
re-scoped.

## Historical restart context (2026-12-08)

The user reports the assembled Rev-D STM32F405/SuperMini HAT matches the
preserved `My_Edits` PCB. Limited isolated tests have demonstrated ST-Link
access, PB12-driven D12/D13, native USB CDC, local AHT20 access, main-board I2C
ACKs, and a CrowPanel diagnostic UART round trip. The findings and evidence
limits are recorded in the [F405 bench
record](docs/FIRMWARE_DEVELOPMENT_PLAN.md#rev-d-f405-initial-bench-record).
They do not establish full-application compatibility, rail control, protection,
or electrical/fabrication qualification. PR #135 aligns the main `f405rg`
startup pin map and records its limited startup check; remaining firmware-to-PCB
and connector gates stay open under #126.

The project has shifted to a bring-up-first path.

**Recent progress:**
- Completed design simplification: migrated from adjustable 3-channel architecture to single +5V_Boot rail
- Connector contract verification passing (10 signal mappings validated across regulator↔HAT interface)
- Both RegulatorRevB and HAT-RevB boards electrically verified and ready for order prep

Original bring-up-first direction (context):
1. Use the hardware already built as the learning and validation baseline
2. Keep Rev-B bench work in proven bypass states while Rev-C electrical issues are closed
3. Complete Rev-C regulator and HAT design validation before PCB fabrication release
4. Continue front-panel work inside this repo
5. Evaluate two display paths in parallel:
   - the existing custom front-panel hardware already designed
   - the Elecrow CrowPanel Advance 4.3 inch HMI display
6. Avoid any new display redesign until bench results show it is needed

Current power-hardware status:

- **Rev-D HAT bench bring-up:** the user reports the assembled HAT matches
  the preserved `My_Edits` PCB. Limited tests have demonstrated ST-Link access,
  both PB12-driven pixels, native USB CDC, the local AHT20, and I2C address
  ACKs from the connected main board. This is not full firmware, rail-control,
  protection, or electrical qualification. See the
  [F405 bench record](docs/FIRMWARE_DEVELOPMENT_PLAN.md#rev-d-f405-initial-bench-record).
- The 3.3V regulator selector redesign is bench-proven in normal remote-sense operation; fallback and 5V TLV9352 checks remain open.
- The Rev-B HAT current-range switch remains bypassed pending MOSFET pinout and Vgs validation.
- HAT Rev-C implements four-channel differential OCP with dual INA2180A2 amplifiers and dual TLV1702 comparators.
- HAT Rev-C's 2026-08-14 clean ERC is superseded: a 2026-09-21 check found 82 ERC violations and 161 DRC violations plus 129 unconnected items (see RB-012). RB-012 remains a PCB release gate for Kelvin routing, bypassing, thresholds, hysteresis, footprints, and final DRC/connectivity validation.
- **Rev-D HAT is a hardware-first deliverable:** bare STM32F405RG LQFP64 plus the actual Teyleten Robot ESP32-C3 SuperMini are selected. The October 15 decisions in [#126](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/126) select native F405 USB CDC replacing CH340, a separate custom F405 loader over UART4 (PC10 TX to C3 GPIO0 RX; PC11 RX from GPIO1 TX), and independent ST-Link recovery. They supersede the October 13-14 USB-deferred/bare-MINI-1U proposals. The manually maintained `My_Edits` schematic, project and PCB are preserved under `hardware/kicad/dsp-regulator-hat-rev-d-full/`; the historical partial starter is not a substitute. The firmware pin map is source-aligned and the updated image awaits its bench check; the UART4 loader remains deferred. See the [#126 gate ledger](docs/FIRMWARE_DEVELOPMENT_PLAN.md#issue-126-gate-ledger-2026-12-12) for remaining gates; existing-indicator policy is [#125](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/125). See `docs/HAT_CONTROLLER_EVALUATION.md` for the reconciliation and historical review boundary. Limited bench observations above do not establish fabrication readiness.
- `docs/DEV_STATION_HANDOFF_2026-08-14.md` is historical Rev-B/C context, not the current Rev-D restart checklist.

**F405 firmware status (updated 2026-12-12):** startup/pin alignment (#135),
per-channel output controls (#141), calibrated telemetry (Part F), and the
CrowPanel control/dashboard acceptance (#142) are recorded in the firmware
plan. The WP2 pin/USB boot smoke test passed on the updated F405 image;
`BUDGET` measured 1,360 B peak main-stack use with ~116 KiB headroom. Its
~95 ms loop maximum is the 60 s AHT20 refresh. See the WP2/WP5 board
smoke-test record and remaining Rev-D gates in the firmware plan. For #152,
five initial HSE cold starts and the forced HSI fallback passed. An initial
post-fallback recovery attempt reported CH1 ON and about 5 V at the meter
through SuperMini USB, without F405 native USB or a recovery `BOOTLOG`. A
subsequent controlled no-load recovery with F405 native USB reported HSE,
boot-OFF, `GET OUTPUT` OFF/OFF, and `QSTATE p0=0x00`; the meter stayed below
0.1 V. The first anomaly was not reproduced and its cause is unknown. Final
shutdown/0 V verification after this repeat was not captured; see the firmware
plan. PR #143 keeps unsupported CV status bits clear. The F405 is the only
active controller target; the F103 profiles are legacy references. Build and
smoke-test results do not establish current-limit regulation, protection
qualification, or full electrical/fabrication readiness.

## Hardware scope in this repo

- External supply 12V feeds the regulator and HAT control stack
- Regulator board generates the main rails (+5V, +3.3V primary; +12V intermediate)
- HAT board handles measurement, feedback, and control behavior
- Front-panel display path is now treated as a system integration problem, not a redesign-first task
- USB hub files are retained as reference and redesign starting point where needed

## Hardware board status

**DSP-Regulator-RevB:** Ready for order
- ERC: 0 electrical errors (8 library warnings, non-critical)
- Connector contract: Verified against HAT-RevB (all 10 required signal mappings present)
- Latest netlist export: 2026-06-11 01:43:33

**DSP-Regulator-HAT-RevB:** Ready for order
- ERC: Clean (0 errors, 0 warnings)
- Connector contract: Verified with Regulator-RevB (all 10 required signal mappings present)
- Latest netlist export: 2026-06-11 01:10:51
- Design: Single +5V_Boot rail (simplified from adjustable 3-channel architecture)

These Rev-B files remain the built/bench baseline. Active redesign work now lives in the corresponding Rev-C project folders; do not release Rev-C fabrication outputs until its tracker gates are closed.

## Firmware status

Current firmware work in this repo includes:

- logical rail telemetry mapping
- automatic range selection support
- per-rail calibration and persistent configuration storage
- current-limit operating modes
- TFT front-panel support hooks

The active [CrowPanel UI plan](docs/display-project/crowpanel-screens-tracker.md)
adapts FNIRSI DPS-150 / IPS3608 styling to fixed +5V/+3.3V rails with editable
current limits and channel-specific output control. Main is STOP ALL only;
Detail owns each channel's ON/OFF under #128. It includes the issue/PR sequence
and VS Code Copilot session prompts; definitive CV/CC indication remains
gated on hardware validation.

## Historical Rev-B/C bench priorities

These earlier tasks remain reference/backlog items, not the next Rev-D
power-up procedure. Use #126 and the F405 checklist for the current restart.

- Complete DRC checks and generate fabrication outputs for RegulatorRevB and HAT-RevB
- Place orders for both boards
- Safe first power-up and validation of the new boards
- Confirm regulator and HAT behavior on the bench
- Resume front-panel display bring-up
- Map the existing front-panel connector to the smart-display interface as needed

## Useful project references

- docs/SYSTEM_DEVELOPMENT_WORKFLOW.md — branch/PR workflow now in effect
- docs/FIRMWARE_DEVELOPMENT_PLAN.md — firmware feature inventory and milestone/branch plan
- docs/FAN_CONTROL_DEFINITION.md — issue #28 enclosure fan-control behavior spec (draft; tach path pending #29)
- docs/display-project/README.md
- docs/GPIO_PINOUT.md
- docs/USB_HUB_CHANGE_TRACKER.md
- docs/datasheets/README.md — local datasheet library; search with `python scripts/datasheet.py find <part>` before fetching
