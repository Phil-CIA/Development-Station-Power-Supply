# Rev-D F405 UART4 loader

Issue #149. **Experimental; first UART installation and app boot observed.**
The remaining board tests have not been completed. Host tests and builds do
not establish that the board is safe to update.
Further programming, power-interruption testing and recovery require
separately authorized bench work. Do not use the loader as a hardware
safety interlock.

## Baseline and safety

The active target is `f405rg` (STM32F405RGT6, 1 MiB internal flash). Its
standard application links at `0x08000000`. The test board now has the
experimental loader and a loader-managed relocated application. Loader
operations do not touch the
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
   install and request boot. The observed board tests are recorded below.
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
BOOT0 low selects main flash. BOOT0-high system-memory behavior remains
**unverified**. Holding F405 NRST does not force the regulator's latched
outputs OFF (#153).

## Pre-provisioning baseline

On 2026-12-14, the operator reported independently isolated outputs and
measured F405 VDD at 3.27 V. The ST-Link identified device ID `0x413`, a
1 MiB STM32F405/F407-family target, and reported approximately 3.22 V. Read
protection was level 0 and sectors 0–11 were not write-protected; no option
bytes were changed. The operator identified the C3 bridge as COM7, which
enumerated as an Espressif USB serial device; COM4 enumerated as the F405.

Two independent 1 MiB internal-flash reads matched SHA-256
`19e5883135dade8eb50b2527300a6677184a7120d6c9deedaad889edeb204e4c`.
The copies are stored outside the repository. Their agreement verifies the
reads, not restore behavior; external flash was not backed up or modified.
No loader provisioning, rail switching, output-voltage measurement, or
board-acceptance test was performed during the pre-provisioning baseline.

## Initial loader provisioning

On 2026-12-14, after separate operator authorization, STM32CubeProgrammer
erased loader sectors 0–3, programmed the loader binary, and reported
`Download verified successfully`. The binary SHA-256 was
`76dffbd8e6a6f780788e668e75274ed5d9905c1aadd02b29b0f66ddeec7d179c`.
Sector 4 was erased separately and all 65,536 bytes read back as `0xFF`.
No mass erase, external flash write or option-byte change was requested.

Immediately afterward the core was observed in a HardFault with execution
originating in the debugger's RAM programming stub. A debugger hardware-reset
request did not visibly clear that state in this attempt; a subsequent
software reset started the loader. Through COM7 the C3 answered `C3:PING`
and the loader returned status showing an empty journal and no active image.
This is not a complete BOOT0/NRST recovery test or a successful firmware
transfer. The operator reported BOOT0 low and NRST connected, with one meter
available; output voltage was not measured during this step.

## First UART4 installation

After separate authorization, the operator reported CH1 isolated and
reading 0 V before the update. The sender transferred the relocated image
through COM7, reported installation confirmed and a boot request accepted.
The installed 72,436-byte active image read back over ST-Link with SHA-256
`7b25f92936890e5d9fe19963b01a929419e32fb170fbb94a426b777891880407`,
matching the built binary. `VTOR` read `0x08020000`, the program counter was
in the active slot, and UART4 returned `ACK:PONG` and
`ACK:OUTPUT CH1=OFF CH2=OFF` from the application.

The operator reported CH1 stayed at 0 V throughout this run. CH2 was not
monitored during it. The relocated application retains its normal
external-flash boot behavior, including erasing the bring-up scratch sector;
no external configuration change was requested.

For a separately authorized second update, the sender received the
application's update-entry acknowledgement and then installed a
distinguishable test binary: the same application with the four-byte `I149`
marker appended. The 72,440-byte active readback matched the test image's
SHA-256 `b28cea76138dd37aaa38685cacc1238af46ef6c1b0d627ce7a8278a11437e5a3`.
`VTOR` again read `0x08020000`, the program counter was in the active slot,
and the application returned `ACK:PONG` and OFF/OFF register replies. The
operator reported CH2 stayed at 0 V throughout this run; CH1 was not monitored
during it. The two measurements were not simultaneous, and register replies
are not voltage measurements.

In a later separately authorized update, the same 72,440-byte marked image
was installed again while both isolated outputs were monitored. The operator
reported both channels at 0 V before entry and no observed change during
entry, transfer, installation, or boot. The active readback matched SHA-256
`b28cea76138dd37aaa38685cacc1238af46ef6c1b0d627ce7a8278a11437e5a3`;
the application returned `ACK:PONG` and reported OFF/OFF registers. This
observation is limited by the monitors' ability to catch transients.

## Invalid-image rejection

With separate authorization, the application entered the loader and the
loader rejected a frame with an invalid CRC, a wrong-target header, an image
with a non-Thumb reset vector, and an image whose received data did not match
its declared CRC. The two invalid images were written to staging only. After
each rejection, loader status still reported the previous active image valid.
The loader booted that image; its 72,440-byte readback retained SHA-256
`b28cea76138dd37aaa38685cacc1238af46ef6c1b0d627ce7a8278a11437e5a3`,
and the application answered `CMD:PING` and reported OFF/OFF registers.
The operator reported CH1 at 0 V throughout; CH2 was not monitored in this
run. Power-loss behavior and physical OFF through resets remain separate
acceptance checks.

## Interrupted staging transfer

With separate authorization, the loader accepted a new image header and the
first 28 of 72,440 bytes; no install command was sent. The operator removed
the C3 USB supply, reported F405 VDD reached 0 V, and restored power. The
previous active application booted and answered `CMD:PING`; `VTOR` read
`0x08020000`, and its complete active-slot image readback retained SHA-256
`b28cea76138dd37aaa38685cacc1238af46ef6c1b0d627ce7a8278a11437e5a3`.
The app reported OFF/OFF registers after boot. Output voltage was not
monitored during this cut; the operator reported no unexpected behavior.
This tests interruption before installation, not during active-slot erase or
copy.

In a separately authorized repeat, the loader accepted 28 of 72,436 bytes and
no install command was sent. The operator monitored both isolated outputs,
removed C3 USB power, and reported both outputs at 0 V during power-down and
F405 VDD at 0.0001 V while disconnected. After power was restored, the
operator reported an output reading of 0.0010 V and no observed change.
The prior 72,440-byte application booted and answered `CMD:PING`; active
readback retained SHA-256
`b28cea76138dd37aaa38685cacc1238af46ef6c1b0d627ce7a8278a11437e5a3`.
These readings are limited by the monitoring instruments' ability to catch
transients.

## Interrupted installation

In a separately authorized test, the complete 72,436-byte image was staged and
an ST-Link hardware breakpoint halted the loader immediately after the first
active-slot program-word call, with installation incomplete. The operator
removed C3 USB power, confirmed F405 VDD reached 0 V, and restored power
after the debugger was released. The loader resumed installation; the
recovery journal contains matching `Installing` and `Active` records, and
the recovered active image readback matched the staged binary's SHA-256
`7b25f92936890e5d9fe19963b01a929419e32fb170fbb94a426b777891880407`.
The app booted with `VTOR=0x08020000`, answered `CMD:PING` and reported
OFF/OFF registers. Output voltage was not monitored during the cut.

The breakpoint stopped the CPU between flash operations; this demonstrates
recovery from an incomplete installation, not a power cut during an
individual erase or programming pulse.

## ST-Link application restoration

With separate operator authorization, sector 5 was deliberately erased to
damage the active application. STM32CubeProgrammer reported a sector erase
error, but an independent read of all 131,072 bytes showed `0xFF`. The
operator authorized proceeding after the unexpected result. The application
was restored over ST-Link at `0x08020000`; the programmer erased sector 5,
programmed the 72,436-byte image and reported successful verification. An
independent readback matched SHA-256
`7b25f92936890e5d9fe19963b01a929419e32fb170fbb94a426b777891880407`.
After a software reset the application returned `ACK:PONG` and reported
OFF/OFF registers. The operator reported CH1 at 0 V before the erase and
reported "nothing" during the erase; this is not a recorded numerical reading
throughout restoration. CH2 was not monitored.

The loader's response to the damaged application was not checked before
restoring it. This test restored the relocated application only; it did not
restore the full pre-loader backup or demonstrate BOOT0-high behavior or
hardware NRST recovery from a damaged application.

With BOOT0 reported low and outputs isolated, the operator then pressed and
released S1, reported a reset indication and reported CH1 at 0 V during and
afterward. The application subsequently answered `CMD:PING` and reported
OFF/OFF registers. CH2 was not monitored; this does not demonstrate ST-Link
connect-under-reset or reset recovery with a damaged application.

In a separately authorized test, STM32CubeProgrammer connected to the same
F405 using `mode=UR` and reported hardware reset, then ran the core. BOOT0
remained low; the operator reported no accessible, clearly identified BOOT0
jumper or test point. An initial application ping received no reply; a later
ping and the output-status query succeeded. With both outputs isolated and
monitored simultaneously, the operator reported both channels at 0 V before
the test and no observed change during or afterward. This observation is
limited to this reset test and the monitors' ability to catch transients.
Connect-under-reset programming of a damaged application was not tested.

## Board acceptance still pending

Separately authorize and record output-off observations and voltage
measurement through interrupted installation recovery, and BOOT0-high
behavior if the signal can be safely accessed. The initial installation
interruption test did not monitor output voltages.
