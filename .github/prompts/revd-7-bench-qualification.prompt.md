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
4. Run B (C3-only back-feed and J12.3 source) before D (dual USB). If B finds a
   second source or back-feed, mark D **Blocked**.
5. No overload or destructive stimulus for fault latency. If no safe, observable
   fault path is confirmed, mark it **Blocked/Deferred** with the reason.
   Never claim OCP or current-limit qualification (#77).
6. Loader update-interruption testing is out of scope; it belongs to the UART4
   loader issue.

## Reporting

- For each check, add a row to the #147 section of
  `docs/FIRMWARE_DEVELOPMENT_PLAN.md`. Include the board and image (commit or
  flash SHA-256), setup and stimulus, expected and observed results, evidence
  (console excerpt, operator reading, or trace file outside the repository),
  and **Pass/Fail/Blocked/Deferred**. Replace the matching "Open check" row
  rather than duplicating it.
- After each work package, commit with the Copilot co-author trailer and push.
- At the end, post one comment on #147 (`gh issue comment 147 --body-file ...`)
  with a per-checkbox status table, links to the commits/PRs, and any decisions
  needed from the owner. Do not tick issue checkboxes or close #147 unless every
  item is Pass or explicitly deferred by the owner to a named follow-up issue.
- Mark a PR description bench-tested only for the checks that actually ran.
