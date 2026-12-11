# Rev-D first-light runsheet

Goal: turn one rail on safely from the F405 and see real V/I, using the
per-channel output commands from #128. Stop at any step that does not match
the expected result and record what you saw.

Firmware: `stm32-bluepill-bringup` env `f405rg` built from the branch that adds
`OUTPUT CH1|CH2 ON|OFF` / `STOP ALL` / `GET OUTPUT`.

## Command contract (what the firmware does)

| Command | Effect | Reply |
|---|---|---|
| `CMD:OUTPUT CH1 ON` | Fresh fault sample must read OK, then AW P0.1 HIGH (CH1 high path), P0.2 LOW | `ACK:OUTPUT CH1 ON` or `ERR:... refused fault=...` |
| `CMD:OUTPUT CH2 ON` | Same, P0.3 HIGH (CH2 high path), P0.4 LOW | as above |
| `CMD:OUTPUT CH1\|CH2 OFF` | Clears that channel's high and low path bits | `ACK:OUTPUT CHn OFF` |
| `CMD:STOP ALL` (alias `CMD:OUTPUT OFF`) | Clears P0.1–P0.4 | `ACK:STOP ALL` (alias: `ACK:OUTPUT OFF`) + `EVT:OUTPUT OFF` |
| `CMD:GET OUTPUT` | Reports commanded state | `ACK:OUTPUT CH1=OFF CH2=OFF` (ON / OFF / UNKNOWN) |
| `CMD:OUTPUT ON` | Rejected | `ERR:OUTPUT ON unsupported...` |

- Every write is verified by reading back the AW output register; a failed
  write reports `UNKNOWN`, never `OFF`.
- Boot always drives both channels OFF (`output: boot CH1=OFF CH2=OFF`).
- P0.0/P0.5 (Q3/Q9 buck ON/OFF) are never touched by these commands.
- Raw bench gate commands (`Q1ON`…`Q5ON`, `Q612ON`) mark the affected channel
  `UNKNOWN`; use `CMD:STOP ALL` to get back to a confirmed OFF.
- An ACK is the commanded state, not a measured rail. The meter is the truth.
- On the USB/debug console, prefix with `CMD:`. The CrowPanel link uses the same
  commands. CrowPanel firmware on `phil-cia-crowpanel-output-controls` uses
  them (Main = STOP ALL only, per-channel ON/OFF on Detail); older panel images
  still send the rejected `OUTPUT ON`. See Part G.

## Part A — PB14 / AW9523_INT meter check (information only)

**Result (2026-12-10, operator):** J18.4 read LOW with the ribbon connected
and floated to 3.3 V with the regulator-side INT wire removed. The regulator
AW9523 (U5) is holding INT low. Cause found in firmware: the AW powers up and
soft-resets with every interrupt enabled, the library then disables them, and
the firmware only ever read the P0 input register. A P1 interrupt latched
before that point can only be cleared by reading P1 (datasheet p. 11), so INT
stayed low. The firmware now enables interrupts on P0.6/P0.7 only, disables
P1, reads both input ports at boot, and reads P1 on every fault sample. An AW
reset restores the all-enabled defaults, so the firmware also reads the
interrupt-enable registers back on every fault sample and once a second, and
reapplies the policy if they changed (`aw95xx: int_en was ... (reset?)`).
This bounds a reset-induced LOW to about a second; it is not an instant fix.
Re-check after flashing (Part B step 3).

**Post-flash result (2026-12-10, operator):** with the regulator-side INT
wire reconnected, J18.4 measured **3.28 V** to GND. `FAULTDIAG` reported
`sample=OK P0.6=HIGH P0.7=HIGH INT_before=HIGH INT_after=HIGH last_evt=CLEAR`.
U5.22 was not measured and `INTDIAG` was not run in this pass. The one-time
USB CDC boot lines were not captured because the port re-enumerated after
reset; neither required boot string was observed, and no failure boot string
was observed. Part C used live `GET OUTPUT`, `QSTATE`, and `FAULTDIAG`
readback to establish the running state.

Original check, kept for reference:

Channel ON does **not** depend on INT: ON takes a fresh I2C fault sample. This
check only explains the LOW seen on PB14.

Setup: HAT powered from the main board, outputs off, loads disconnected.

1. Measure DC voltage HAT J18 pin 4 (PB14) to GND. Firmware enables the MCU
   internal pull-up, so an undriven line reads ~3.3 V.
2. Measure regulator U5 pin 22 (`~INT`) to GND, or the R43 end that joins it.
3. Run `FAULTDIAG` then `INTDIAG` on the console and re-measure step 1.

| Result | Meaning | Action |
|---|---|---|
| J18.4 ≈ 3.3 V | Line idles high now | Note it; nothing to do |
| J18.4 ≈ 0 V and U5.22 ≈ 3.3 V | Something other than the AW pulls the line low (ribbon wiring / connector pin) | Record under #126 as a Rev-D wiring item |
| Both ≈ 0 V, stays low after `FAULTDIAG` | AW holding INT; `INTDIAG` shows which port has interrupts enabled (0 = enabled) | Record register values under #126 |
| Both ≈ 0 V, releases after `FAULTDIAG` | Normal latched interrupt, cleared by the P0 read | Note it; nothing to do |

Record: J18.4 V, U5.22 V, `FAULTDIAG` line, `INTDIAG` line.

## Part B — Flash

1. Back up internal flash with ST-Link (as before), then
   `pio run -e f405rg -t upload` from `stm32-bluepill-bringup`.
2. Open the USB CDC console at 115200. The F405 prints its boot log about
   150 ms after reset, before Windows re-attaches the COM port, so the lines are
   normally missed live. Send `BOOTLOG`: it replays the exact setup() output,
   captured in RAM at boot, as `bootlog| ...` lines between `bootlog: begin`
   and `bootlog: end`. Expect `bootlog| output: boot CH1=OFF CH2=OFF`.
   If it says `boot OFF not confirmed` or `bootlog: end (TRUNCATED)` hides the
   line, stop. Read-back commands (`GET OUTPUT`, `QSTATE`) do not substitute
   for the boot line.
3. With the regulator INT wire reconnected, expect the boot line (from
   `BOOTLOG`) `aw95xx boot: int_en p0=0x3F p1=0xFF OK INT=HIGH`, and J18.4 ≈ 3.3 V on the
   meter. If INT is still LOW, note it under #126 and continue; channel ON
   does not depend on INT.

## Part C — No-load first light

Setup: 12 V bench supply, current limit about 300 mA, loads disconnected,
meter on the output terminal of the channel under test.

| Step | Command | Expect |
|---|---|---|
| C1 | `CMD:GET OUTPUT` | `OUTPUT CH1=OFF CH2=OFF` |
| C2 | `QSTATE` | `p0=0x00` |
| C3 | `FAULTDIAG` | `sample=OK P0.6=HIGH P0.7=HIGH` |
| C4 | `CMD:OUTPUT CH1 ON` | ACK; meter ≈ 5.0 V on CH1; CH2 ≈ 0 V |
| C5 | `QSTATE`, `INANOW` | `p0=0x02`; INA CH1 bus ≈ 5 V |
| C6 | `CMD:STOP ALL` | meter → ≈ 0 V; `p0=0x00` |
| C7 | `CMD:OUTPUT CH2 ON` | meter ≈ 3.3 V on CH2; CH1 ≈ 0 V; `p0=0x08` |
| C8 | `CMD:STOP ALL` | both ≈ 0 V |
| C9 | `CMD:OUTPUT CH1 ON`, `CMD:OUTPUT CH2 ON` | both rails up together |
| C10 | `CMD:OUTPUT CH1 OFF` | CH1 drops, CH2 stays up |
| C11 | `CMD:STOP ALL` | both ≈ 0 V |
| C12 | `CMD:OUTPUT ON` | `ERR:OUTPUT ON unsupported...`; nothing turns on |

If a rail does not come up with its high-path bit set (or appears without it),
stop and record `QSTATE` and meter readings. That means the CH mapping
assumption (high path = output switch) is wrong for this board.

## Part D — Light load

Raise the supply limit to about 1 A. One channel at a time, then STOP ALL.

| Step | Load | Expect |
|---|---|---|
| D1 | CH1, 10 Ω (≈0.5 A, 2.5 W) | meter V in 4.75–5.25 V; INA current within ~10% of V/R |
| D2 | CH2, 10 Ω (≈0.33 A, 1.1 W) | meter V in 3.135–3.465 V; INA current within ~10% of V/R |

## Part E — Loaded dropout diagnosis (after D1 failed, 2026-12-10)

D1 failed: with 10 Ω on CH1 the controller dropped out. Right after the ACK,
`QSTATE` showed `c0=0x00`, meaning the regulator AW9523 itself had reset
(firmware policy is `c0=0xC0`). It runs on +3.3V Boot, so that rail most
likely dipped. This is the operator's observation and the likely cause, not
a proven root cause: no +3.3V reading or scope trace was captured. All
outputs were left OFF afterwards.

Power path (regulator Rev-C netlist): J3 → F1 → **RT1 (5 Ω cold NTC)** →
+12V → three LM2596 bucks (U2 CH1, U4 CH2, U8 +5V_Boot). +3.3V Boot is made
on the HAT from +5V_Boot and returned over J7.3. CH1 load current does not
flow through the boot rails, so a CH1 load can only drag +3.3V Boot down
through the shared +12V input. Suspects, most likely first:

1. Bench supply current limit still near Part C's ~300 mA, so the supply
   drops into CC and 12 V collapses.
2. Drop across the cold 5 Ω NTC RT1 (≈2.5 V at 0.5 A input) plus the load
   step and output-capacitor inrush.

Steps (outputs OFF before each change; meter or scope on +12V at J7.4):

| Step | Action | Record |
|---|---|---|
| E1 | Set supply limit to **1.2 A** at 12.0 V. Confirm CC indicator is off. | Limit, idle current |
| E2 | No load. `CMD:OUTPUT CH1 ON`. | J7.4 V, J7.3 (+3.3V Boot) V, supply current |
| E3 | `CMD:STOP ALL`, connect 10 Ω, then `CMD:OUTPUT CH1 ON`. Watch the supply CC light. | CC yes/no, J7.4 V, J7.3 V, J3 V (before RT1), CH1 meter V, `QSTATE`, `INANOW` |
| E4 | `CMD:STOP ALL`. | All 0 V |

- If E3 passes: limit was the cause. Rerun D1, then D2.
- If E3 fails and J3 ≫ J7.4: RT1 drop. Note it under #126; bypass or replace
  RT1 is a hardware decision.
- If E3 fails with J7.4 steady but J7.3 collapsing: the HAT 3.3 V regulator
  or the +5V_Boot path is the issue. Measure J7.2 (+5V_Boot) during the step.

Firmware from `be20011` on: if the AW9523 resets, the firmware logs
`aw95xx: reset detected ...`, re-initialises it, forces both channels to a
confirmed OFF and sends `EVT:OUTPUT OFF`. `GET OUTPUT` therefore no longer
reports a channel ON that the reset dropped. Reflash before Part E.

## Part F — Current reading fix and calibration (after Part E)

Part E proved both rails hold under 10 Ω, but INA current read about 7.5× low.
Cause: the firmware divided the HIGH-range shunt voltage by 200 mΩ, while
R7/R37 are 20 mΩ (10× error, documented in `CALIBRATION_WORKFLOW_2026-09-23.md`).
The firmware now uses 20 mΩ. The remaining ~30% over-read matches about
5–7 mΩ of extra copper resistance in the sense path, which the per-rail
`CALSET` current gain absorbs. Expected gains are roughly 0.70–0.78.

Setup: supply 12.0 V, limit ≥1.2 A, ammeter **in series** with the 10 Ω load.
`CALSET` writes flash immediately.

| Step | Action | Record |
|---|---|---|
| F1 | Flash build with the 20 mΩ fix; `BOOTLOG` boot lines; `CALSHOW` | cal lines (expect ig=1.00000, ioff=0.00) |
| F2 | CH1 10 Ω + series ammeter; `CMD:OUTPUT CH1 ON`; `INANOW` | ammeter A, INA CH1 mA |
| F3 | `CMD:STOP ALL`. `ig5 = ammeter_mA / INA_mA`. `CALSET 5V 1 0 <ig5> 0` | CALSHOW line |
| F4 | `CMD:OUTPUT CH1 ON`; `INANOW` | `ina cal 5V: ... mA (telemetry)` within ±5% of ammeter → PASS; then STOP ALL. The `ina 5V` raw line is uncalibrated by design. |
| F5–F7 | Repeat F2–F4 for CH2 with `CALSET 3V3 1 0 <ig3> 0` | as above |

If the raw INA reading in F2 is not about 25–40% above the ammeter, stop:
the copper-resistance explanation does not fit, so do not calibrate.
F5 (CH2, 2026-12-10) **failed** this gate: raw 430 mA vs 306 mA ammeter,
ratio 1.405. It stays recorded as a fail. A CH2-specific gate of 1.25–1.55 is
**proposed, not approved or applied**. The case for it: the 2026-10-07 CH2
capture gave about 1.49 (456 mA raw ×10 vs 306.7 mA from V/R), which means an
effective shunt of about 28–30 mΩ, against about 27 mΩ on CH1. If the
operator approves that gate, F5 must be re-measured under it before any CH2
`CALSET`; the failed result is not reclassified.
(First CH1 run: raw 620 mA vs 458 mA ammeter, ratio 1.354; `ig5 = 0.74194`
predicts 460 mA. The first F4 "fail" read the raw line, before `INANOW`
printed the calibrated value.)

## Part G — CrowPanel output controls (#128 panel side)

Flash the panel from `main` (includes PR #141) with
`scripts\guarded-flash.ps1 -Target crowpanel -Action upload`. F405 image
unchanged. 10 Ω on each channel, meter on each output, supply limit as in
Part D. Watch the CrowPanel console for `udi ack/err/evt` lines.

| Step | Action | Expect |
|---|---|---|
| G0 | Boot both; watch the link chip for 30 s | Stays `LIVE` between the 5 s telemetry frames (STALE only after 7.5 s without a frame) |
| G1 | Boot both; wait for LIVE | Main `STOP ALL` sub-line `CH1 OFF  CH2 OFF`; cards `OUTPUT OFF`. Before the first `GET OUTPUT` reply: `CH1 ?  CH2 ?` / `OUTPUT ?`, never OFF |
| G2 | Main: look for any ON control | None. Setup shows `Outputs (read-only)` and has no Output field |
| G3 | Open CH1 Detail; tap `CH1 OFF / tap to turn ON`; tap CANCEL | Dialog `TURN CH1 ON?`; CANCEL sends nothing; meter 0 V |
| G4 | Tap again; wait 10 s | Dialog closes; notice `CH1 ON cancelled - confirmation timed out` |
| G5 | Tap; TURN ON | `CMD:OUTPUT CH1 ON` sent; notice `ACK OUTPUT CH1 ON - check measured V/I`; button `CH1 ON / tap to turn OFF`; card ON state; meter ≈ 5 V. CH2 unchanged |
| G6 | CH2 Detail: turn CH2 ON the same way | Both ON at once; Main sub-line `CH1 ON  CH2 ON` |
| G7 | CH2 Detail: tap `CH2 ON` once | `CMD:OUTPUT CH2 OFF` with no confirm; CH2 ≈ 0 V; CH1 still ON |
| G8 | Main: tap `STOP ALL` | `ACK STOP ALL`; both ≈ 0 V; sub-line `CH1 OFF  CH2 OFF` |
| G9 | CH1 ON again, then on Detail tap the small `STOP ALL` | Both OFF |
| G10 | CH1 ON; unplug the UDI cable for > 8 s | Link STALE; channel states go `?`; channel button `stale - no control`; `STOP ALL` still tappable (`NOT SENT` / no-ACK notice is expected). Reconnect: `GET OUTPUT` restores `CH1 ON`. Finish with STOP ALL |
| G11 | Console: `UDI_OUTPUT CH1 ON` then `UDI_OUTPUT STOP` | Same ACK/EVT handling as the touch path |

D9 is a heartbeat LED and is not checked here. Record results in the F405
bench record and in #128.

## Part H — Dual-rail dashboard evidence (#78)

Same image and setup as Part G. Take a photo of the whole panel for each
H1–H8 step and keep the CrowPanel console log. If a state can't be produced
safely, record it as **not captured**. Don't mark it passed.

| Step | Action | Photo / expect |
|---|---|---|
| H1 | Boot the panel with UDI already disconnected | **UNKNOWN**: link chip `UNKNOWN`; cards `UNKNOWN` / `No telemetry yet`. Disconnecting after receiving telemetry tests STALE instead. |
| H2 | Plug UDI in; outputs OFF | **OFF**: `LIVE`; both cards `OUTPUT OFF`; V/A/W visible; `I LIMIT` shows a confirmed value |
| H3 | CH1 and CH2 ON (Part G path) | **LIVE ON**: both cards `ON - BELOW LIMIT`; V/I/P match the meters within about 1% |
| H4 | Starting from LIVE, disconnect UDI for > 8 s | **STALE**: chip `STALE n s`; cards `NO DATA - STALE` with last values retained and dimmed; Main STOP ALL sub-line `CH1 ?  CH2 ?` |
| H5 | Reconnect; console `DEMO ON` | **DEMO**: chip `DEMO DATA`; cards `DEMO DATA`; no output control. `DEMO OFF` afterwards |
| H6 | Any host trip flag (OVP/OCP/OTP) | **FAULT**: card `TRIP` with the flag named. Only if a trip can be produced safely; otherwise **not captured** |
| H7 | CH1 ON, steady load. Setup editor (or `EDIT LIMIT in Setup` on Detail): set CH1 limit to a new value, Apply | **Limit-only update**: Main card `I LIMIT` redraws to the new value while V/I do not change |
| H8 | Console: `UDI_ILIM CH1 5000` | **Local rejection**: `ERR UDI_ILIM: not sent: above channel maximum`; no command reaches the host and the card limit should not change. This does not test a host ERR. |
| H9 | Touch only: Main → CH1 card → Detail → Back; Main → CH2; bottom nav Setup / Graph / Settings and back | Every screen reachable by touch; no text clipped or overlapping on Main, Detail, the ON dialog, or the card status lines |

Record the results and photo file names in #78. The Part G ACK lines show
successful host commands; the H8 log shows a display-side validation error.

## Record

Add a row per step to the F405 bench record in
`docs/FIRMWARE_DEVELOPMENT_PLAN.md`: command, console reply, meter V, INA V/I,
supply current, pass/fail.
