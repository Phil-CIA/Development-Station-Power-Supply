---
mode: agent
description: "Rev-D session 7 — operator-assisted F405/SuperMini HAT bench qualification (#147)"
---
Work on issue #147, Rev-D bench qualification, with the operator at the bench.
Follow work packages A–F in the issue's "Rev-D bench qualification work plan"
artifact (`gh issue view 147`, plus the issue's attached plan) and the open
check table in the `#### Rev-D F405/SuperMini qualification (#147, ...)` section
of `docs/FIRMWARE_DEVELOPMENT_PLAN.md`.

Read first: `README.md`, `docs/SYSTEM_DEVELOPMENT_WORKFLOW.md`, that firmware-plan
section, `docs/REVD_FIRST_LIGHT_RUNSHEET.md`, and the electrical desk review in
`hardware/kicad/dsp-regulator-hat-rev-d-full/README.md`.

Branch: if PR #150 is still open, commit to its branch
`phil-cia-rev-d-bench-qualification`; otherwise start `docs/revd-147-bench-results`
from fresh `origin/main`. Put firmware changes (HSE clock, fan diagnostic) in a
separate `firmware/<topic>` branch and PR. Do not start them until PR #146's
firmware is on `main`; it merged into `phil-cia-rev-d-f405-completion-plan`.

## What you do vs. what the operator does

- **You:** use the F405 USB CDC console (`0483:5740`, 115200; pyserial is in
  `%USERPROFILE%\.platformio\penv\Scripts\python.exe`), capture `BOOTLOG`,
  `CMD:GET OUTPUT`, `QSTATE`, `BUDGET`, `CALSHOW` and `FAULTDIAG`, and build with
  `%USERPROFILE%\.platformio\penv\Scripts\pio.exe run -e f405rg` in
  `stm32-bluepill-bringup`. Tell the operator one step at a time and record the
  result.
- **Operator only:** meter and scope readings, connecting or disconnecting power
  or USB, power cycles, reset or ST-Link halt, loads, and mechanical checks.
  Ask for each reading with `ask_user`. Never invent, infer, or fill in a value
  the operator did not report.

## Safety rules (hard stops)

1. Before any step that applies power, enables an output, resets, halts, or
   flashes, state the setup and the expected result, then wait for the operator
   to confirm. Do not send `CMD:OUTPUT ... ON`, raw `Q*ON` commands, `CFGSAVE`,
   `CFGRESET`, `CFGERASE`, or `CALSET` without explicit approval for that step.
2. Before any flash, back up the full 1 MiB internal flash outside the
   repository and record its SHA-256. Complete work package C on the installed
   image before flashing anything.
3. Keep test channels unloaded unless the operator explicitly approves a load,
   and use a current-limited supply. If an output stays on, comes back on
   unexpectedly, or behaves unexpectedly, have the operator cut power. Then
   send `CMD:STOP ALL` if the console is alive, mark that check **Fail**, and
   stop that work package.
4. SuperMini USB back-feeding `+5V_Boot` is by design (4.67 V measured
   2026-12-12) and does not block D. Stop only if J12.3 shows a second 3.3 V source.
5. No overload or destructive stimulus for fault latency. If no safe, observable
   fault path is confirmed, mark it **Blocked/Deferred** with the reason.
   Never claim OCP or current-limit qualification (#77).
6. Loader update-interruption testing is out of scope; it belongs to the UART4
   loader issue.

## Reporting (required: update the firmware plan and comment on #147)

Report to both places below. Do not report only in chat.

### 1. Update `docs/FIRMWARE_DEVELOPMENT_PLAN.md`

In the `#### Rev-D F405/SuperMini qualification (#147, ...)` section, add a
`##### Bench results` table under the "Open check" table with exactly these
columns:

```markdown
| Check | Date | Board / image | Setup and stimulus | Expected | Observed | Evidence | Result |
|---|---|---|---|---|---|---|---|
| C3-only USB back-feed | 2026-12-13 | HAT Rev-D; image `<commit or flash SHA-256>` | HAT off main board; only C3 USB attached | `+5V_Boot` ≈ 0 V | `+5V_Boot` = <operator reading> V | Operator meter reading | Pass |
```

- One row per issue checkbox (split rows for reset, brownout and halt, and
  for each channel state tested). `Result` is exactly one of **Pass**,
  **Fail**, **Blocked** or **Deferred**; for Blocked/Deferred, name the
  reason and any follow-up issue in `Observed`.
- `Evidence` is a console excerpt, the operator's reported reading, or a
  trace path outside the repository. Use only values the operator reported.
- When a check has a result, remove its row from the "Open check" table, or
  note there that it is now recorded below.
- After each work package, commit only the relevant docs with the Copilot
  co-author trailer, then push.

### 2. Post one status comment on #147

When all work packages are done or stopped, write the comment to a temporary
file outside the repository and post it with
`gh issue comment 147 --repo Phil-CIA/Development-Station-Power-Supply --body-file <file>`.
Use this format:

```markdown
## Rev-D bench qualification status (<date>)

Image: `<commit or flash SHA-256>` · Results: `docs/FIRMWARE_DEVELOPMENT_PLAN.md` (<commit link>)

| Issue checkbox | Result | Key evidence |
|---|---|---|
| Reset / brownout; outputs safe on reset and ST-Link halt | Pass/Fail/Blocked/Deferred | one line |
| ... one row per checkbox in the issue body ... | | |

**Failures / stops:** <check, what happened, power cut? yes/no> or "None"
**Decisions needed from owner:** <list> or "None"
**Commits / PRs:** <links>
```

- Do not tick issue checkboxes or close #147 unless every item is Pass or
  explicitly deferred by the owner to a named follow-up issue.
- In a PR description, mark as bench-tested only the checks that actually ran.
