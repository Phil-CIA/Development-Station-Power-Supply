# ESP32-C3 SuperMini bridge (Rev-D HAT U2)

Minimal firmware for the Teyleten ESP32-C3 SuperMini on the Rev-D HAT (#148):
a USB CDC ↔ F405 UART4 bridge with a small framed stub. The network role (#82)
and a raw UART4 loader transport are not implemented yet.

| C3 pin | Net | F405 |
|---|---|---|
| GPIO0 (UART RX) | `TXD_ESP` | PC10, UART4 TX |
| GPIO1 (UART TX) | `RXD_ESP` | PC11, UART4 RX |
| GPIO5/6/7 | spare | PB6/PB7/PD2 — left unconfigured on both sides |

Link: 115200 8N1. Nothing is sent to the F405 at boot.

## Behavior

- F405 → PC: transparent byte copy.
- PC → F405: line-based (LF ends a line, CR ignored, 120-char limit). Lines
  starting `C3:` are handled locally; every other line is forwarded with LF.
  - `C3:PING` → `C3:PONG`
  - `C3:INFO` → firmware version, link settings and counters
- At boot the C3 prints `C3:BOOT <version>` on USB only.

The F405 answers a read-only `CMD:` subset on this link (`PING`, `ECHO`,
`GET OUTPUT|STATE|ILIM CHx`); output/limit writes return `ERR:READONLY`. See
`stm32-bluepill-bringup/README.md`.

## Build / flash

Flash through the SuperMini's own USB (the F405 keeps running; the link is idle
while the C3 resets):

```powershell
& $env:USERPROFILE\.platformio\penv\Scripts\pio.exe run -e esp32c3 -t upload
& $env:USERPROFILE\.platformio\penv\Scripts\pio.exe device monitor
```

If the upload does not start, hold BOOT, tap RESET, release BOOT, and retry.

If esptool stops at `Changing baud rate ... No serial data received` (seen on
the bench after the first flash), flash the app with the ROM loader instead:

```powershell
& $env:USERPROFILE\.platformio\penv\Scripts\esptool.exe --chip esp32c3 --port COMx --no-stub write_flash 0x10000 .pio\build\esp32c3\firmware.bin
```

## Bench check

Open the C3 USB port and send:

```
C3:PING          -> C3:PONG
CMD:PING         -> ACK:PONG
CMD:ECHO hello   -> ACK:ECHO hello
CMD:GET OUTPUT   -> ACK:OUTPUT CH1=OFF CH2=OFF
CMD:OUTPUT CH1 ON -> ERR:READONLY
```

`scripts/c3_link_check.py` runs this plus an echo burst and compares the F405
`BUDGET` loop timing before and after.
