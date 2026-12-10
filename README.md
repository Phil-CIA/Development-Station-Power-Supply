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

## Now / Next / Parked (2026-12-10)

Start here. Detailed evidence limits are in the sections below and in
`docs/FIRMWARE_DEVELOPMENT_PLAN.md`.

**Now — first light on Rev-D:** turn one rail on safely from the F405 and see
real V/I over USB CDC, then on the CrowPanel. Bench steps:
[docs/REVD_FIRST_LIGHT_RUNSHEET.md](docs/REVD_FIRST_LIGHT_RUNSHEET.md).

1. Meter check of PB14 / `AW9523_INT` (J18 pin 4): pull-up present? Does the
   line release after the AW input port is read or the AW is reset? Record the
   result under #126. No further interrupt-diagnostic firmware.
2. Per-channel output commands per the #128 contract: `OUTPUT CH1|CH2 ON|OFF`,
   `STOP ALL`, `GET OUTPUT`; `OUTPUT ON` rejected; boot is all OFF.
3. First-light bench run: low current limit, no load, then light load; compare
   INA telemetry with a meter; record in the F405 bench record.

**Next:** CrowPanel output controls (Main = STOP ALL, Detail = two-step ON and
OFF, live V/I) under #128/#78; CV/CC truth (#77); VSET/MODE (#73).

**Parked** (label `parked`): fan control (#31–#36), startup self-tests
(#37–#40), WiFi clock (#82), next hardware revision (#95), spare-ADC rails
(#122), LED policy (#125). F103 profile work stays closed.

## Current restart direction (2026-12-08)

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

Current plan:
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
- **Rev-D HAT is a hardware-first deliverable:** bare STM32F405RG LQFP64 plus the actual Teyleten Robot ESP32-C3 SuperMini are selected. The October 15 decisions in [#126](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/126) select native F405 USB CDC replacing CH340, a separate custom F405 loader over UART4 (PC10 TX to C3 GPIO0 RX; PC11 RX from GPIO1 TX), and independent ST-Link recovery. They supersede the October 13-14 USB-deferred/bare-MINI-1U proposals. The manually maintained `My_Edits` schematic, project and PCB are preserved under `hardware/kicad/dsp-regulator-hat-rev-d-full/`; the historical partial starter is not a substitute. Firmware pin alignment, electrical/footprint qualification, PCB/DRC, and remaining bench validation are open under #126; existing-indicator policy is [#125](https://github.com/Phil-CIA/Development-Station-Power-Supply/issues/125). See `docs/HAT_CONTROLLER_EVALUATION.md` for the reconciliation and historical review boundary. Limited bench observations above do not establish fabrication readiness.
- `docs/DEV_STATION_HANDOFF_2026-08-14.md` is historical Rev-B/C context, not the current Rev-D restart checklist.

**Immediate firmware priority (2026-12-08):** The Rev-D F405 startup/pin-alignment
stage is recorded in PR #135. The next firmware stage is telemetry work, tracked
separately; the limited startup evidence does not establish telemetry, rail
control, protection, or electrical/fabrication qualification. Do not return to
F103 profile optimization. See `docs/FIRMWARE_DEVELOPMENT_PLAN.md` and issue
#126 for remaining gates.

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
