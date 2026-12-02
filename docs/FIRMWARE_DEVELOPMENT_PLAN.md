# Firmware Development Plan

Status: active. This is the feature inventory and branch plan for firmware
work going forward, replacing "figure it out from old handoff docs" with a
single tracked list. Follow `docs/SYSTEM_DEVELOPMENT_WORKFLOW.md` for how to
branch, PR, and merge each item below.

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
| HAT controller-of-record | `stm32-bluepill-bringup/` | STM32F103C8T6 "Blue Pill" | The actual bench controller going forward per `platformio.ini`. Currently the least complete and doesn't build (issue #3). |
| Rev-D F405 firmware target | `stm32-bluepill-bringup/` (`env:f405rg`) | STM32F405RGT6 | Build-only migration target using the frozen Rev-D pin contract; not bench-tested and not hardware-ready. |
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
| In scope now | Replace placeholder status/protection bytes with real bits only for signals that actually exist in Rev-C; explicitly mark unavailable fault sources as unavailable. |
| Out of scope now | Claiming OVP/OCP/OTP coverage not backed by routed net + firmware read path. |
| Exit criteria | 1) `status` and `protection_flags` are computed from real runtime state (not constants). 2) Each reported fault bit maps to a documented source and polarity. 3) Unavailable signals are represented as "not observed on this revision" rather than fake values. |
| Required evidence | Bit-level mapping table in PR description + validation log excerpt showing asserted and cleared states. |
| Base artifacts | `stm32-bluepill-bringup/src/main.cpp`, `docs/FIRMWARE_DEVELOPMENT_PLAN.md` feature table, `docs/STM32_BLUEPILL_PIN_TABLE.md` |

### Bucket 4: Telemetry and display-link contract

| Item | Definition |
|---|---|
| In scope now | Keep STM32 telemetry frame and CrowPanel parser/UI bindings synchronized with `CMD:`/`ACK:`/`ERR:`/`EVT:` behavior and binary frame schema used today. |
| Out of scope now | New protocol families or incompatible framing changes without migration plan. |
| Exit criteria | 1) End-to-end telemetry frame parse passes on bench. 2) Setup-screen controls round-trip through command channel (read, edit, write, ACK/ERR handling). 3) Protocol docs stay aligned with shipped behavior. |
| Required evidence | Host/display serial logs for at least one successful command round-trip and one error case; UI behavior notes. |
| Base artifacts | `stm32-bluepill-bringup/src/main.cpp`, `crowpanel-43-bringup/src/disp_link_slave.*`, `crowpanel-43-bringup/src/main.cpp`, `docs/DISPLAY_INTERFACE_STANDARD.md` |

### Bucket 5: Config/persistence/calibration

| Item | Definition |
|---|---|
| In scope now | Versioned load/save/reset/erase config flow on STM32 external flash, calibration coefficient persistence, safe defaults on missing/corrupt config. |
| Out of scope now | Broad data-model redesign without migration handling. |
| Exit criteria | 1) Cold boot restores expected persisted values. 2) Reset-to-defaults path is deterministic. 3) Version mismatch/corruption path recovers safely and logs reason. |
| Required evidence | Before/after persistence logs and one intentional invalid-config recovery run. |
| Base artifacts | `stm32-bluepill-bringup/src/main.cpp`, `src/rev1/main.cpp` (reference), W25Q128 handling paths |

### Bucket 6: Bring-up diagnostics and recovery paths

| Item | Definition |
|---|---|
| In scope now | Boot diagnostics, explicit warnings for unavailable hardware contracts, and operator-visible recovery hints for common bring-up failure modes. |
| Out of scope now | Silent fallback behavior that hides hardware/contract problems. |
| Exit criteria | 1) Startup log clearly states target revision assumptions and unavailable paths. 2) Major initialization failures produce actionable messages. 3) Bench operator can distinguish wiring/contract fault from firmware crash using logs alone. |
| Required evidence | Boot log snippets covering normal boot and at least one induced failure path. |
| Base artifacts | `stm32-bluepill-bringup/src/main.cpp`, PR logs/screenshots, this plan doc |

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
| #78 Dual-rail instrument dashboard | Bucket 4 | #76 spec merged (#80); first LVGL Main/Detail implemented on `display/fnirsi-dual-rail-dashboard`, build-verified, not bench-tested; Iset editor is a separate later phase; truthful CV/CC gated by #77 |
| #77 Fixed-rail current-limiting / CV-CC status validation | Bucket 3 | Evidence first; depends on real Bucket 2 control paths and Bucket 4 status mapping |
| #74 / #75 Touch-only Setup interaction and visual clarity | Bucket 4 | #71 closed unmerged. Iset slider + numeric-keypad editor implemented on `display/touch-current-limit-editor` (display-side, existing `ILIM`/`GET ILIM`; no voltage editor or manual CV/CC selector): build-verified, NOT bench-tested; Setup keeps its own screen but shares the editor's tracked write. Other #75 Setup-affordance items stay open |
| #73 VSET / recovery-MODE request | Bucket 4 | VSET is not required by the fixed-rail UI plan; re-scope before execution. Recovery modes remain separate under #14 |
| #40 CrowPanel startup test | Bucket 4 | In scope now |
| #38 SPI memory test | Bucket 5 | In scope now |
| #27 Bootup log and testing | Bucket 6 | In scope now |
| #101 STM32F103C8 flash headroom and size budget | Bucket 6 | Markdown plan with sequential plain-text VS Code agent handoffs and coordinator approval gates in [issue-101-agent-plan.md](firmware-buckets/issue-101-agent-plan.md). Step 1 baseline verified and Gate A accepted. Step 2 implementation completed on branch `phil-cia-stm32-flash-headroom`: CDC removed and console consolidated to single USART1 owner; pinned AW9523/BusIO unchanged. Step 3 implementation adds two maintained STM32 profiles using one compile-time bring-up flag (`STM32_ENABLE_BRINGUP_BENCH_COMMANDS`) with shared PlatformIO inheritance: compact/default `bluepill_f103c8` (bench commands disabled) and full-bench `bluepill_f103c8_bench` (bench commands enabled). Step 6 implementation extends existing CI to build both maintained STM32 profiles, enforce complete-image flash limits (compact 52,428 bytes, full-bench 65,536 bytes), and publish per-profile build/size evidence artifacts. Flash is tracked with two methods: PlatformIO metric - Step 1 64,892/644, Step 2 51,980/13,556, Step 3 compact 44,956/20,580, Step 3 bench 52,256/13,280; complete loadable image - Step 1 65,216/320, Step 2 52,300/13,236, Step 3 compact 45,276/20,260, Step 3 bench 52,576/12,960. Step 7/7b bounded bench evidence captured on 2026-10-09 at source commit `6ff3562`: compact/full-bench uploads PASS, compact unsupported bench-command responses PASS, full-bench read-only diagnostics PASS, CrowPanel-observed telemetry PASS, and PA0/PA1/PA2 steady-state DMM checks PASS (OWON XDM1014, H2 reference, each <= 0.02 V, user-agreed logic LOW). Step 7c follow-up from current HEAD `6f21a07` (docs-only delta from `77275f0`) preserved upload provenance and ran one approved startup-capture window with COM7 DTR/RTS disabled, but startup banner/flash/config-recovery boot lines were NOT CAPTURED; only periodic `st ...` health lines were recorded. User-reported D9-to-D15 AW9523 P1_0 label mapping is logged as pending schematic verification and is not used as rail-enable proof. Keep these scope limits explicit: direct USART3 `GET STATE` / `GET CFGREC` plus malformed-host-command STM32 `ERR:` injection remain BLOCKED with the current CrowPanel CLI path. Do not treat this bounded checkpoint as full bench acceptance. |
| #33 Milestone C AHT20 fan curve | Bucket 6 | In scope now (diagnostics + validation evidence) |
| #35 Milestone E bench fan-validation evidence capture | Bucket 6 | In scope now |
| #25 Add OTA and Wi-Fi | Bucket 5 | Out of scope for Rev-C bench bring-up unless explicitly re-scoped |
| #102 HAT controller upgrade | Hardware/firmware migration (future Rev-D; separate from Rev-C buckets) | F405 PlatformIO target added with the frozen Rev-D board pin header, USB CDC on OTG FS PA11/PA12 with PA9 VBUS sensing, USART1 debug, USART3 UDI, and UART4 C3 interface. Both F103 and F405 builds are required; F405 remains build-only with no hardware or bench validation claimed. Migration and Rev-D verification remain tracked in `docs/HAT_CONTROLLER_EVALUATION.md`. Continue compatible Rev-C firmware and bench work in parallel. |
| #17 Milestone 4 custom panel UDI+LVGL rewrite | Bucket 4 | Out of scope now (secondary/paused path) |
| #3 STM32 HardwareSerial compile mismatch (closed) | Bucket 1 | Regression watch: reopen/new issue if compile break reappears |

Issue #101 Step 7c clarification (2026-10-09):

- Keep the original bounded startup-capture window status as NOT CAPTURED
   (startup banner not present in the listed Step 7c capture files).
- User later provided a separate COM7 transcript and confirmed it came from a
   physical Blue Pill RESET press during active recording (not monitor restart),
   approximately 4-5 minutes into that session.
- Treat this as follow-on startup evidence in a separate session; do not
   retroactively relabel the original Step 7c attempt.
- Bounded post-reset console check then ran in a new COM7 session (no continuity
   claim with prior ended handle), with one pass each of HELP, DIAG, CFGSHOW and
   timestamped TX/RX capture artifact:
   `C:\Users\user\.copilot\session-state\cd3b8893-68ec-424a-8864-b63ffb19c6b0\files\issue-101-step7c\com7-post-reset-help-diag-cfgshow-20261009.log`.
- Reported startup values from the user-preserved transcript are:
   `flash: erase/program/readback PASS` and `[CFG] REC r=O d=0 s=0`.
- D9/D15 remains a user-reported indicator mapping only, not measured
   rail-enable state evidence.

Issue #101 scope closeout disposition (2026-10-09):

- Closeout for flash-headroom scope accepts: compact/full-bench flash budget enforcement,
   single-owner USART1 console consolidation, compact/full-bench command behavior,
   and bounded bench evidence captured under the recorded setup.
- Remaining checks are explicitly deferred validation for follow-on work, not
   passes and not waived system requirements: direct USART3 `GET STATE`/`GET CFGREC`
   and malformed-host-command STM32 `ERR:` checks via current CrowPanel CLI path,
   induced fault IRQ/EVT and induced recovery checks, full cold-boot
   persistence/recovery matrix, runtime heap/stack/timing evidence, and
   startup-transient validation beyond steady-state PA0/PA1/PA2 LOW evidence.
- Keep evidence streams separate: Step 7/7b bench observations are tied to source
   commit `6ff3562`; Step 7c reset-verified transcript is follow-on evidence and
   does not relabel earlier NOT CAPTURED startup-capture windows.

## Six bucket scoping PRs (documentation-first, bench execution prep)

These PRs are scoping/control PRs only. Do not mix in firmware behavior
expansion until the scoping PR for the relevant bucket is merged.

| Priority | Bucket | Planned branch | PR scope | Required artifacts in PR description |
|---|---|---|---|---|
| 1 | Bucket 1 | `docs/firmware-bucket-1-pin-net-scope` | Contract tables, net ownership, and unrouted-signal policy | Netlist refs + pin-table diff + explicit unrouted list |
| 2 | Bucket 6 | `docs/firmware-bucket-6-bringup-recovery-scope` | Startup diagnostics, failure taxonomy, operator recovery expectations | Normal boot + induced-failure logs and recovery steps |
| 3 | Bucket 4 | `docs/firmware-bucket-4-telemetry-display-scope` | Command/telemetry contract limits and evidence matrix | Host/display command round-trip logs with one error case |
| 4 | Bucket 2 | `docs/firmware-bucket-2-rail-control-scope` | Rail enable/disable behavior boundaries and safe-state expectations | Bench state table + rail transition captures |
| 5 | Bucket 3 | `docs/firmware-bucket-3-fault-scope` | Fault-bit ownership tied to routed signals only | Bit-source map + asserted/cleared fault evidence |
| 6 | Bucket 5 | `docs/firmware-bucket-5-config-persistence-scope` | Persistence/calibration ownership, corruption behavior, reset semantics | Cold-boot persistence log + invalid-config recovery log |

## Feature inventory

| Feature | Status | Where | Notes |
|---|---|---|---|
| Rail V/I telemetry read (INA3221) | ✅ Done | `stm32-bluepill-bringup/src/main.cpp` | Real hardware reads for +5V and +3.3V rails. |
| Extended UART telemetry frame, STM32 → display | ✅ Implemented both ends | `stm32-bluepill-bringup/src/main.cpp` (`publishTelemetry`) + `crowpanel-43-bringup/src/disp_link_slave.cpp` (`parseFrame`) | Frame layouts match on both ends and STM32 target now builds. Bench end-to-end capture remains required for bucket exit evidence. |
| CrowPanel LVGL UI skeleton (Splash/Setup/Main/Graph/Settings) | ✅ Done | `crowpanel-43-bringup/src/main.cpp` | All five screens exist and navigate. |
| CrowPanel Main/Graph screens bound to live telemetry | ⚠️ Partially implemented | `crowpanel-43-bringup/src/main.cpp` | Graph screen: strip-recorder Graph (D5a/D5b merged: PSRAM history, four pens, feed rate, pause, pen show/hide) plus per-channel Micro view (D5c, `phil-cia-crowpanel-strip-recorder-microview`: Detail/Graph entry, separate V/I bands and axes, autoscale with hysteresis; builds and was flashed and user-reviewed as good enough for this iteration; individual checks are not itemised, see the screens tracker). Main is now the fixed-rail dashboard (CH1 +5 V / CH2 +3.3 V cards, per-rail confirmed `I LIMIT`, status that never asserts CC, shared OUTPUT with ERR/no-ACK notice) with a single-channel detail screen (selected-rail V/I chart, read-only nominal and confirmed Iset). Build-verified only; bench evidence pending. A demo generator (labelled DEMO, centered on 5 V / 3.3 V) remains for use without an STM32. |
| Fault/status reporting (OVP/OCP/OTP, output-enable, CV/CC) | ⚠️ Runtime-derived, AW9523-interrupt sourced | `stm32-bluepill-bringup/src/main.cpp` (telemetry publish path) | `status` and `protection_flags` are computed from live state (channel enable/CV-CC, OVP thresholds, thermal warn/OTP). Rev-C fault path uses AW9523 input + `AW9523_INT` (`PB7`) to signal MCU fault handling; direct STM32 `FAULT_CRITICAL_SUM` GPIO remains disabled (`PIN_FAULT_CRITICAL_SUM = -1`). |
| Fan control + tach contract (Rev-C) | ⚠️ Hardware control path only, no tach net | `hardware/kicad/dsp-regulator-hat-rev-c/DSP-Regulator-HAT-RevC.net` + `docs/STM32_BLUEPILL_PIN_TABLE.md` | Current Rev-C J7 is a 2-pin fan control connector and does not expose a dedicated tach signal. Treat fan as open-loop for this revision unless hardware adds a tach net. |
| Rail auto-range (low/high shunt path) | ⚠️ Reference only, not ported | `src/rev1/main.cpp` | Exists and works on the legacy ESP32 firmware. Needs a design decision before porting (see Milestone 3). |
| Per-rail calibration + persistent config storage | ✅ STM32 persistence + explicit recovery reason surface | `src/rev1/main.cpp` (`Preferences`/NVS) + `stm32-bluepill-bringup/src/main.cpp` (W25Q128) | STM32 now has versioned external-flash config load/save/reset/erase wiring, persisted per-rail calibration coefficients/default D9 path state, deterministic boot recovery summary (`[CFG] REC r=<code> d=<0|1> s=<0|1>`), and additive `CMD:GET CFGREC` reason-code readback (`O/F/N/V/L/C/G` for OK/Flash/NoSig/Version/Length/CRC/Gain). |
| Current-limit operating modes (LATCH/HICCUP/MONITOR) | ⚠️ Reference only, not ported | `src/rev1/main.cpp` | HAT Rev-C implements OCP trip in hardware (dual INA2180A2 + TLV1702 comparators per README), so this isn't a straight port — firmware's job becomes reading/latching a hardware trip, not computing one. Needs a design pass, not a copy-paste. |
| CrowPanel Setup screen parameter editing | ⚠️ Partially implemented | `crowpanel-43-bringup/src/main.cpp` | Setup now binds real host values for Output Enable and CH1/CH2 current limits (`CMD:GET ...` read on entry, `CMD:OUTPUT`/`CMD:ILIM` write on apply). The select/edit/commit flow now follows encoder semantics (rotate/press/long-press), currently mapped to Setup controls and `SETUP_ENC` serial commands for bring-up validation. Its ILIM commit now goes through the same tracked, serialized write as the Iset editor (zero writes blocked). |
| CrowPanel Iset slider/keypad editor (#74/#75, Bucket 4) | ⚠️ Build-verified; NOT bench-tested | `crowpanel-43-bringup/src/main.cpp`, `ilim_core.h`, `ilim_core_checks.h`, `disp_link_slave.*` | Detail > tap Iset opens a modal (slider step 10 mA, exact keypad 1 mA, zero writes blocked, host range CH1 0..3000 / CH2 0..2000 mA). Apply sends one `ILIM CHn <mA>`; only a matching ACK/EVT (or a readback after timeout/link loss) confirms it. `disp_link_slave` now queues every ACK/ERR/EVT line (FIFO, drop counter) instead of last-line-wins. Pure parse/state logic is verified by `static_assert` at build time. Limit is a RAM value in the STM32 (not persisted, no hardware ISET path); see the screens tracker. |
| CrowPanel Settings screen submenus | ✅ Done | `crowpanel-43-bringup/src/main.cpp` | Settings now has working System/DataSet/About submenus with live fields and interactions: System (language, brightness, volume, theme), DataSet (preset group M1–M6), About (model/build/uptime), plus touch navigation and `SETTINGS_ENC` rotate/press/long-press support for deterministic bring-up testing. |
| Display → host command channel (`CMD:`/`ACK:`/`ERR:`/`EVT:`) | ⚠️ Expanded and in use | `stm32-bluepill-bringup/src/main.cpp` + `crowpanel-43-bringup/src/disp_link_slave.*` + `crowpanel-43-bringup/src/main.cpp` | Parser/framing is now wired to Setup UI flow: `OUTPUT`/`ILIM` write commands plus `GET OUTPUT`, `GET ILIM CH1|CH2`, `GET STATE`, and additive `GET CFGREC` readback commands with ACK/ERR/EVT parsing on the display. Fault transitions now emit immediate `EVT:FAULT TRIP` / `EVT:FAULT CLEAR` from the AW9523 interrupt path. Bench validation remains open. |
| Bring-up diagnostics + recovery hints (Bucket 6) | ⚠️ In progress | `stm32-bluepill-bringup/src/main.cpp` | Startup and manual `DIAG` now emit compact contract/health snapshots (including Rev-C AW9523 fault-path mode) for repeatable bench log capture; richer recovery-path coverage remains open for follow-on work. |
| Custom front-panel board (ESP32-C6) UDI + LVGL rewrite | ❌ Not started | `src/rev1/display_main.cpp` | Paused/secondary path. Needs the Phase 3 rewrite described in `docs/display-project/README.md` before it reaches parity with CrowPanel. |
| STM32 build + bench evidence (#101) | ⚠️ Build and partial bench evidence captured | `stm32-bluepill-bringup/` | Step 1 baseline (CDC enabled): PlatformIO 64,892/65,536 flash and 5,536 B RAM; complete image 65,216/65,536. Step 2 (CDC removed + single-owner USART1 console): PlatformIO 51,980/65,536 flash and 2,000 B RAM; complete image 52,300/65,536. Step 3 profiles (shared config, no CDC in either): compact `bluepill_f103c8` PlatformIO 44,956/65,536 flash and 2,000 B RAM; complete image 45,276/65,536. Full-bench `bluepill_f103c8_bench` PlatformIO 52,256/65,536 flash and 2,000 B RAM; complete image 52,576/65,536. Step 7/7b (2026-10-09, source commit `6ff3562`): compact/full-bench uploads PASS, compact read-only shell checks PASS (including explicit unsupported bench-command responses), full-bench read-only diagnostics PASS, and CrowPanel-observed USART3 telemetry plus `GET OUTPUT`/`GET ILIM` ACKs PASS. Under user-authorized isolated-output conditions, CrowPanel automatically emitted OUTPUT/ILIM host traffic during Setup (`udi ack: OUTPUT ON`, `udi ack: ILIM CH1 2500`, `udi ack: ILIM CH2 1500`); these were not manually issued by the agent. Group 2 pin-state evidence now captured: OWON XDM1014, H2 ground reference, PA0/PA1/PA2 each <= 0.02 V and user-agreed logic LOW (steady-state DMM evidence only, not startup-glitch verification). Step 7c startup-capture follow-up from installed full-bench image: COM7 capture ran with DTR/RTS disabled under one approved reset window, but startup sequence was NOT CAPTURED (no boot banner/flash/config-recovery lines; periodic `st ...` lines only), so no startup-sequenced HELP/DIAG/CFGSHOW results were produced in that window. Keep unresolved scope explicit: direct `GET STATE`/`GET CFGREC` and malformed-host-command STM32 `ERR:` injection through CrowPanel CLI remain BLOCKED. |
| STM32 main reconciliation (#101) | ✅ Locally build-verified; not bench-tested | `stm32-bluepill-bringup/` | After integrating Rev-D pin headers: compact F103 PlatformIO flash 44,944 B, RAM 2,000 B, complete image 45,264 B; bench F103 flash 52,236 B, RAM 2,000 B, complete image 52,556 B. Both approved image budgets and ELF span cross-checks pass; all five checker tests pass. No parser rewrite included. Historical bench evidence above does not validate these new binaries. |
| Rev-D STM32 build | ✅ F405 build-only target | `stm32-bluepill-bringup/` | Reconciled `f405rg` build: 66,252 / 1,048,576 B PlatformIO flash, 6,428 / 131,072 B RAM, complete image 66,708 B. The F405 target retains USB CDC, board-specific pins, and full bring-up commands. F103 image-budget limits do not apply to this target. Hardware is unavailable and it has not been bench-tested. |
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
