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
  commands. Current CrowPanel firmware still sends `OUTPUT ON` from Main; that
  is now rejected until the panel is updated (Main = STOP ALL only). Known
  panel follow-up: a `GET OUTPUT` reply arriving while an OUTPUT command is
  pending can clear that pending command early (prefix match on `OUTPUT`).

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
2. Open the USB CDC console at 115200. Expect `output: boot CH1=OFF CH2=OFF`.
   If it says `boot OFF not confirmed`, stop.
3. With the regulator INT wire reconnected, expect the boot line
   `aw95xx boot: int_en p0=0x3F p1=0xFF OK INT=HIGH`, and J18.4 ≈ 3.3 V on the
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

## Record

Add a row per step to the F405 bench record in
`docs/FIRMWARE_DEVELOPMENT_PLAN.md`: command, console reply, meter V, INA V/I,
supply current, pass/fail.
