# Bucket 2 rail-control scope (5V / 3V3 / CH3)

Status: scope complete; bench evidence transcription pending for closure.

This document defines what Bucket 2 is allowed to claim on current hardware, how to run the bench checks, and what evidence is required for closure.

## Current execution snapshot (2026-09-26)

- Scope/policy/matrix definition is complete in this branch.
- In this worktree snapshot, operator evidence rows (`B2-S0`..`B2-S7`) are not yet transcribed in the table below.
- Closure state remains **evidence pending** until those rows are filled and reviewed against acceptance criteria.

## Why this matters now

Bucket 6 diagnostics/recovery evidence establishes that startup/failure signaling is actionable. Bucket 2 uses that baseline to prove rail-control behavior without over-claiming electrical switching proof when paths are in bypass states.

## In-scope behavior contract

- Deterministic safe boot defaults:
  - `PA0/PA1/PA2` control outputs initialize inactive in `setup()`.
  - AW9523 boot init enforces default low policy on control outputs before runtime commands.
- Deterministic command behavior:
  - D9 output path control commands (`CMD:OUTPUT ON|OFF`, `D9ON|D9OFF|D9FLASH`) are acknowledged and produce expected state/log transitions.
  - Q6/Q12 control commands (`Q612ON|Q612OFF`) produce expected control-path state transitions with correlated `QSTATE` and `INARAILS` trends.
- Evidence language must separate:
  - command-path/state validation
  - switched-path electrical proof

## Out of scope

- Rail architecture redesign.
- New regulator-board feature expansion unrelated to 5V/3V3/CH3 control behavior.
- Claiming that D9 commands alone prove end-to-end switched power transfer while the hardware path is configured in bypass states.

## Control-path policy (D9 and Q6/Q12)

### D9 policy

- D9 checks are **command-path + state-visibility checks**.
- Required evidence:
  - command acknowledgement (`ACK` or equivalent serial response),
  - observable state/log transition.
- Do not use D9 command success by itself as switched-path electrical proof in bypass configurations.

### Q6/Q12 policy

- Use explicit OFF→ON→OFF sequence to prove command/state consistency:
  - `Q612OFF` → `QSTATE` → `INARAILS`
  - `Q612ON`  → `QSTATE` → `INARAILS`
  - `Q612OFF` → `QSTATE` → `INARAILS`
- Pass criteria emphasize trend/correlation repeatability, not one-shot deltas.

## Bench worksheet (single-run minimum)

| Step | Command(s) | Expected observation | Evidence to capture | Pass/Fail rule |
|---|---|---|---|---|
| 0 | Boot + `QSTATE` + `INARAILS` | Baseline state emitted and parseable | Serial log clip + baseline row in state table | Pass if baseline is complete and unambiguous |
| 1 | `D9OFF` | OFF acknowledgement + OFF state/log | ACK/log line + state table update | Pass if response/state match OFF intent |
| 2 | `D9ON` | ON acknowledgement + ON state/log | ACK/log line + state table update | Pass if response/state match ON intent |
| 3 | `D9FLASH` | Flash action log/ACK present | Log clip showing flash cycle start/end | Pass if sequence runs and returns to controlled state |
| 4 | `Q612OFF` + `QSTATE` + `INARAILS` | OFF-side control/telemetry trend | Combined log clip + table row | Pass if OFF correlation is coherent |
| 5 | `Q612ON` + `QSTATE` + `INARAILS` | ON-side control/telemetry trend | Combined log clip + table row | Pass if ON correlation is coherent |
| 6 | `Q612OFF` + `QSTATE` + `INARAILS` | Return-to-OFF repeatability | Combined log clip + table row | Pass if OFF state repeats consistently |
| 7 (optional) | `QSEQ` | Tagged sequence output for quick replay | Tagged log transcript | Informational only unless mapped back to steps 4-6 |

## Copy/paste bench execution script (single operator run)

Run the commands below in order on the STM32 bring-up console and paste the full transcript into the evidence record.

```text
# Bucket 2 bench script: D9 + Q6/Q12 matrix
# Claim boundary reminder:
# - D9 = command/state-path validation
# - Do not claim switched-path electrical proof from D9 alone in bypass states

QSTATE
INARAILS

D9OFF
QSTATE
INARAILS

D9ON
QSTATE
INARAILS

D9FLASH
QSTATE
INARAILS

Q612OFF
QSTATE
INARAILS

Q612ON
QSTATE
INARAILS

Q612OFF
QSTATE
INARAILS

# Optional replay helper (informational)
QSEQ
```

## Prefilled evidence table (operator data entry)

Fill one row per executed step. Keep claim-separation explicit: command/state validation vs switched-path proof limits in bypass.

| Step ID | Command(s) | Expected observation (prefilled) | Observed serial/log evidence (operator fill) | Measurement notes (operator fill) | Pass/Fail |
|---|---|---|---|---|---|
| B2-S0 | `QSTATE` + `INARAILS` baseline | Baseline state emitted and parseable before toggles |  |  |  |
| B2-S1 | `D9OFF` + `QSTATE` + `INARAILS` | OFF intent acknowledged; OFF state/log visible; treat as command/state validation only |  |  |  |
| B2-S2 | `D9ON` + `QSTATE` + `INARAILS` | ON intent acknowledged; ON state/log visible; treat as command/state validation only |  |  |  |
| B2-S3 | `D9FLASH` + `QSTATE` + `INARAILS` | Flash sequence start/end visible; controlled state restored after sequence |  |  |  |
| B2-S4 | `Q612OFF` + `QSTATE` + `INARAILS` | OFF-side control/telemetry correlation appears coherent |  |  |  |
| B2-S5 | `Q612ON` + `QSTATE` + `INARAILS` | ON-side control/telemetry correlation appears coherent |  |  |  |
| B2-S6 | `Q612OFF` + `QSTATE` + `INARAILS` | Return-to-OFF repeatability is consistent with B2-S4 |  |  |  |
| B2-S7 (opt) | `QSEQ` | Tagged sequence output present for replay traceability |  |  |  |

### Claim-separation checklist (must be completed with evidence table)

- **Command/state validated:** mark which steps prove command handling and state visibility.
- **Switched-path electrical proof:** mark `NOT PROVEN IN BYPASS` unless direct electrical evidence is captured under non-bypass conditions.
- **Confidence uplift path:** note what additional capture points or routing states would upgrade confidence from command/state proof to switched-path proof.

## Acceptance criteria for Bucket 2 closure

1. Policy text is present in active docs and explicitly separates command-path validation from switched-path proof limits.
2. One full Q6/Q12 OFF→ON→OFF run is captured with paired `QSTATE` and `INARAILS` evidence.
3. D9 evidence demonstrates deterministic command/state behavior and is not over-claimed as switched-path proof under bypass.
4. Evidence package is linked in PR/issue context with explicit pass/fail outcomes for each worksheet row.

## Reporting template (use in PR/issue updates)

- **What is proven:** command-path/state behavior and repeatable correlation from worksheet.
- **What is not proven:** any switched-path electrical claim not directly measurable under current bypass state.
- **What would increase confidence next:** additional direct electrical capture points or non-bypass validation conditions.

## References

- `docs/FIRMWARE_DEVELOPMENT_PLAN.md` (Bucket 2 definition)
- `stm32-bluepill-bringup/src/main.cpp` (control-path implementation)
- issue #56 (D9 + Q6/Q12 policy/test matrix context and evidence thread)
