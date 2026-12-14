# Rev-D F405 UART4 loader: design in progress

Issue #149. **Not implemented or bench-tested.** The only code currently added
is a host-tested frame parser; it is not connected to the application or a
loader. Do not flash it or treat this document as an update procedure.

## Baseline and safety

The active target is `f405rg` (STM32F405RGT6, 1 MiB internal flash). Its
installed linker script places the current application at `0x08000000`; the
layout below has not been installed. The existing external W25Q128 config and
scratch sectors at `0x002000` and `0x001000` must not be erased or repurposed.

The regulator AW9523 retains output states while F405 reset is held (#153).
Firmware alone cannot guarantee OFF from an arbitrary starting state through
reset, loss of MCU execution, or a regulator expander fault. Register readback
is not a voltage measurement. Any future bench procedure must independently
establish a safe, de-energized setup and obtain operator approval; a loader
must not be claimed to provide a hardware safety interlock.

## Proposed layout and recovery

Use the existing WP5 proposed map, subject to linker and image-size checks:

| Internal sectors | Addresses | Use |
|---|---|---|
| 0–3 | `0x08000000`–`0x0800FFFF` | loader, 64 KiB |
| 4 | `0x08010000`–`0x0801FFFF` | update journal, 64 KiB |
| 5–7 | `0x08020000`–`0x0807FFFF` | active image, 384 KiB |
| 8–10 | `0x08080000`–`0x080DFFFF` | staging image, 384 KiB |
| 11 | `0x080E0000`–`0x080FFFFF` | unallocated |

Staging consumes space but keeps the active image intact during transfer.
Power loss during installation can still destroy the previous active image:
the loader must survive and resume the copy from an independently verified
staged image. Neither slot is an independently executable rollback image.

Before any active-sector erase, durably record a copy-in-progress state and
the image length/checksum. Use an append-only, integrity-checked journal with
explicit commit markers and defined recovery from torn writes and a full
journal. If the journal is missing or ambiguous, do not jump to the app.
After interruption, revalidate the staging image and restart installation
from sector boundaries; boot only after verifying the installed image and
committing its valid record. Invalid updates leave the old application intact
before installation, or leave a recoverable loader thereafter.

The image format must bind the target, version, declared length, linked
address, and checksum, with strict slot bounds, valid stack pointer and Thumb
reset vector checks. CRC detects accidental corruption only. First installation
requires an explicitly documented ST-Link provisioning procedure, including
the loader, relocated app and valid initial metadata; do not overwrite a
running system without a verified backup and an operator-approved bench step.

## Transport and access

The C3 currently forwards only LF-terminated text lines, up to 120 characters,
and does not reset the F405. The proposed frame uses uppercase hexadecimal:
`UPD1:SSSSSSSS:OO:PAYLOAD:CCCCCCCC`, followed by LF. `SSSSSSSS` is a
32-bit sequence number, `OO` an opcode and `PAYLOAD` up to 32 bytes encoded
as hex. The final field is CRC-32/ISO-HDLC over the ASCII bytes before its
preceding colon. Lines are at most 90 characters excluding LF. The parser
does not define command semantics, retry handling, or authorization.

Recommend a physically controlled, unauthenticated development-only update
path initially: anyone able to inject UART4 traffic can replace firmware;
CRC is not authentication. Do not expose this path to an untrusted network.
Production authentication, signing, key provisioning and rollback protection
remain separate requirements, not properties of this parser.

The eventual entry protocol must force and verify both channel OFF commands
before resetting, refuse entry when OFF cannot be confirmed, and suppress
subsequent output commands. A standalone loader must also independently
establish and verify its OFF state before accepting or continuing an update.
Neither mechanism substitutes for a physical interlock or measured voltage.
The loader must provide a recovery entry when the app is missing, while
protecting loader and journal sectors from arbitrary transfer addresses.

## Remaining work

1. Define command opcodes, image header, ACK/error and bounded retransmission
   semantics; implement the sender and test byte-exact C3 transport.
2. Implement and fault-injection-test the journal, staged transfer and
   interrupted-copy state machine without physical flash operations.
3. Add a separate F405 loader build and relocated application linker script,
   vector relocation and size guards; verify ELF addresses and both builds.
4. Implement safe application-to-loader entry and loader startup, including
   explicit error handling, I2C output readback and boot handoff.
5. Document ST-Link provisioning and recovery, threat limitations and a
   gated, operator-run board procedure.
6. Only with separate permission, perform the issue's UART transfer,
   invalid-image, power-interruption, OFF-state and BOOT0/NRST recovery
   acceptance checks; record actual observations. All remain pending.
