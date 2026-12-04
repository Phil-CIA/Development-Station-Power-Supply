# Rev-D isolated UDI diagnostic

**Build-only; not bench-validated. Do not flash or connect based on this
document alone.** This image replaces the currently flashed I2C diagnostic;
preserve the existing flash backups and agree on a recovery plan first. The
main `f405rg` application has known pin conflicts and is not used.

The image starts native USB CDC and USART3 (candidate PB10 TX, PB11 RX) at
115200 8N1. It sends `EVT:DIAG READY` every five seconds and logs complete
printable received lines on CDC. Every nonempty line gets
`ERR:DIAG commands disabled`; malformed or over-120-byte lines are discarded
through newline and get `ERR:DIAG invalid line`. Empty lines are ignored.
No commands are executed, no `ACK:` or telemetry is emitted, and no rail,
AW9523, LED, I2C, flash, or C3 control is initialized. Peripheral startup,
reset states, external pulls, and uninitialized pins are **not** proof that
the connected system's outputs are safe.

The CrowPanel default UART1 receiver uses IO19 RX and IO20 TX. Its `UDI_STATUS`
shows event/error counters and its Setup refresh sends `CMD:GET` requests;
these can indicate both directions after the gates below. An error response is
expected, not a confirmed configuration. No real measurements or control
function are tested. Avoid output and current-limit actions even though this
diagnostic rejects them.

## Mandatory gates before any bench action

Obtain explicit operator approval for the specific flashing, wiring, power
and test procedure. Confirm the exact board and panel revisions, preserve
backups and an independently reviewed ST-Link recovery path, and verify
output-safe hardware/reset states and loads before energizing. Review actual
PCB routing, assembly, connector orientation, TX/RX direction, and
power-off continuity; do not rely on labels alone.

The committed `My_Edits` PCB associates PB10 with `DISP_UART_RX` through R79
to J9 pin 4, and PB11 with `DISP_UART_TX` through R77 to J9 pin 3. This
conflicts with the older host-side UDI net naming; schematic/PCB association
is not proof of actual continuity, routing or correct cable pinout. Verify the
CrowPanel connector and K1 selection for the actual panel. Do not assume J21
Rev-B wiring or a straight-through cable applies to Rev-D.

Review logic levels, common return, all power sources and USB/programmer
paths, backfeed, unpowered GPIO injection, and startup, shutdown and reset
sequencing for every connected state. USART TX is driven once this image
starts. The event, UART idle level, or connection of USB CDC is not evidence
that a partially powered setup is safe. Stop on uncertainty or unexpected
voltage/current. Issue #95 remains future investigation only and does not
authorize unsafe electrical experiments or a hardware redesign.

## Build and host check

From the repository root:

```powershell
pio run -d stm32-bluepill-bringup\revd_udi_test_project
```

The dependency-free C++ host checks exercise line framing, length limits,
invalid input, resynchronization and diagnostic responses using a fake serial
implementation. With a host C++ compiler:

```powershell
g++ -std=c++11 -Wall -Wextra -pedantic stm32-bluepill-bringup\revd_udi_test_project\tests\line_receiver_test.cpp -o line_receiver_test.exe
g++ -std=c++11 -Wall -Wextra -pedantic -I stm32-bluepill-bringup\revd_udi_test_project\tests stm32-bluepill-bringup\revd_udi_test_project\tests\diagnostic_test.cpp -o diagnostic_test.exe
.\line_receiver_test.exe
.\diagnostic_test.exe
```

These checks do not replace electrical or on-target testing.
