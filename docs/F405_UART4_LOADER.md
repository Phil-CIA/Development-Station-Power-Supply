# Rev-D F405 UART4 loader

Issue #149. **Experimental; not flashed or bench-tested.** Host tests and
builds do not establish that the board is safe to update. Provisioning,
power-interruption testing and recovery require separately authorized bench
work. Do not use the loader as a hardware safety interlock.

## Baseline and safety

The active target is `f405rg` (STM32F405RGT6, 1 MiB internal flash). Its
installed linker script places the current application at `0x08000000`; the
layout below has not been installed. Loader operations do not touch the
external W25Q128. The application still uses config at `0x002000` and erases
its bring-up scratch sector at `0x001000` on each application boot.

The regulator AW9523 retains output states while F405 reset is held (#153).
Firmware alone cannot guarantee OFF from an arbitrary starting state through
reset, loss of MCU execution, or a regulator expander fault. Register readback
is not a voltage measurement. Any future bench procedure must independently
establish a safe, de-energized setup and obtain operator approval; a loader
must not be claimed to provide a hardware safety interlock.

## Layout and recovery

The opt-in builds enforce the WP5 map. ST RM0090 Rev 23, p. 75, Table 5
confirms the F405 sector boundaries. The normal `f405rg` build is unchanged.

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

Before erasing active sectors, the loader commits an `Installing` journal
record containing the image header. Records are append-only and CRC-checked;
the commit word is written last. It verifies staging, recopies from the start
after an interrupted installation, verifies the active image, then commits
`Active` before booting. If staging becomes corrupt during installation, a
new transfer first commits `Recovery`; this prevents booting an unverified
active slot. Missing or corrupt metadata never authorizes a boot.

The journal has 1,820 slots and no automatic garbage collection. It requires
two unused slots for a normal update, or three to replace corrupted staging.
Torn records consume slots. A full/corrupt journal requires separately gated
ST-Link recovery; the UART path does not erase the journal.

The logical image header carries format version, target identifier, linked
address, length and CRC-32. The loader checks slot bounds, initial stack in
main RAM, a Thumb reset vector inside the image, and the complete CRC. These
checks do not prove that the image is correct, safe, authentic or runnable.
The F405 is single-bank: flash operations can stall code execution and UART
service. The stop-and-wait sender allows long erase/install operations.

## Transport and access

The C3 currently forwards only LF-terminated text lines, up to 120 characters,
and does not reset the F405. Frames use uppercase hexadecimal:
`UPD1:SSSSSSSS:OO:PAYLOAD:CCCCCCCC`, followed by LF. `SSSSSSSS` is a
32-bit sequence number, `OO` an opcode and `PAYLOAD` up to 32 bytes encoded
as hex. The final field is CRC-32/ISO-HDLC over the ASCII bytes before its
preceding colon. Lines are at most 90 characters excluding LF. Responses use
the request sequence and opcode OR `0x80`; their first payload byte is status
(`0` means success). An identical retry of the latest request receives the
cached response; the same sequence with different data is rejected.

| Opcode | Request payload | Behavior |
|---|---|---|
| `01` | empty | status: phase, active-valid flag, length, CRC |
| `02` | five little-endian `uint32`: version, target, link, length, CRC | begin; erase staging only |
| `03` | little-endian `uint32` offset, then up to 28 image bytes | sequential data; earlier identical data may be retried |
| `04` | empty | validate, journal and install |
| `05` | empty | boot verified active image |

Version is `1`, target is `0x405`, and link is `0x08020000`. All data
chunks except the final one must be word-aligned. `tools/f405_uart4_update.py`
constructs the header, retries stop-and-wait frames and requires
`--confirm-update` before opening the port.

Recommend a physically controlled, unauthenticated development-only update
path initially: anyone able to inject UART4 traffic can replace firmware;
CRC is not authentication. Do not expose this path to an untrusted network.
Production authentication, signing, key provisioning and rollback protection
remain separate requirements. Sequence numbers are not replay protection.

The opt-in relocated application accepts `CMD:UPDATE` on UART4: it commands
both outputs OFF and verifies their output-register values before acknowledging
and resetting. The ordinary `f405rg` application remains read-only on UART4.
The loader independently clears and reads back the AW9523 output latch,
GPIO mode and direction before updates or handoff. It holds in the loader
for an invalid app, unsafe expander state or any valid incoming frame;
otherwise it attempts a verified app boot after a five-second window.

## Builds and gated provisioning

`f405rg_uart4_loader` builds the 64 KiB loader. `f405rg_loader_app` builds
the application for the active slot and sets `VECT_TAB_OFFSET=0x20000`; its
linker limit is 384 KiB. `tools/check_f405_loader_app.py` checks the linked
region, load span and vectors for both builds. PlatformIO's reported
`maximum_size` is 512 KiB for the relocated environment because the framework
subtracts the 128 KiB offset to derive the actual 384 KiB linker region.
Neither build command programs the board.

First provisioning replaces the beginning of the currently installed
non-relocated application. After separately authorizing a safe, de-energized
bench setup and verifying a recoverable full internal-flash backup:

1. Connect ST-Link SWDIO/SWCLK, ground, target-voltage reference and NRST
   according to the as-built J1/J2 pinout. Confirm supply and reset wiring;
   never assume a debugger supplies the target safely. Check that target VDD
   is in the 2.7–3.6 V range used by the loader's flash erase configuration.
2. With BOOT0 held at its normal low setting, use the debugger to program and
   verify the loader ELF at `0x08000000`. The existing unrelocated application
   extends into sector 4, so explicitly erase and verify **only sector 4**
   before treating it as an empty journal. Do not mass-erase or alter option
   bytes. An empty journal has no bootable application record.
3. Use the C3 bridge and `tools/f405_uart4_update.py --loader-already` with
   the relocated `firmware.bin` and explicit `--confirm-update` to stage,
   install and request boot. These commands have **not** been run on the board.
4. To recover a damaged application, first try the loader. If it cannot
   recover, use ST-Link to connect under reset if supported, then restore a
   verified backup or re-provision loader and journal deliberately. Erasing
   journal sector 4 removes authorization to boot any existing active image;
   it does not erase external configuration.

After separate bench authorization, the sender syntax from
`stm32-bluepill-bringup` is:

```powershell
python tools\f405_uart4_update.py --port COMx --image .pio\build\f405rg_loader_app\firmware.bin --loader-already --confirm-update
```

Omit `--loader-already` when entering from the relocated application. The
option is intended for a loader already awaiting traffic (for example after
first provisioning or an invalid image); a valid app otherwise boots after the
loader's short listening window.

The as-built board has BOOT0 and PB2 pull-downs and an NRST pull-up/S1;
BOOT0 low selects main flash. BOOT0-high system-memory behavior, actual
connect-under-reset wiring and recovery of a deliberately damaged image are
**not verified here**. Holding F405 NRST does not force the regulator's
latched outputs OFF (#153).

## Board acceptance still pending

Separately authorize and record entry, successful transfer/validation/boot,
invalid and corrupt image rejection, power loss during transfer and during
installation, output-off observations and voltage measurement, and ST-Link
recovery including BOOT0/NRST behavior. None is claimed by host tests.
