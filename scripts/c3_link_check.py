"""Bench check for the F405 <-> C3 SuperMini UART4 link (#148).

Sends PING/ECHO/GET/read-only checks through the C3 USB port, runs an echo
burst, and compares the F405 BUDGET loop timing and C3 counters before/after.
Read-only: never sends an output-enabling command except the one expected to
be rejected with ERR:READONLY.

Usage: python scripts/c3_link_check.py [--c3 COMx] [--f405 COMy] [--burst-s 30]
"""

import argparse
import sys
import time

import serial
from serial.tools import list_ports

F405_VIDPID = (0x0483, 0x5740)
C3_VIDPID = (0x303A, 0x1001)


def find_port(vidpid, name, required=True):
    ports = [p.device for p in list_ports.comports() if (p.vid, p.pid) == vidpid]
    if len(ports) != 1:
        if not required and not ports:
            return None
        sys.exit(f"{name}: expected one port with {vidpid[0]:04X}:{vidpid[1]:04X}, found {ports}")
    return ports[0]


def read_lines(port, quiet_s=0.3, max_s=3.0):
    lines, buf = [], b""
    start = last = time.monotonic()
    while time.monotonic() - start < max_s:
        chunk = port.read(port.in_waiting or 1)
        if chunk:
            buf += chunk
            last = time.monotonic()
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                text = raw.decode(errors="replace").strip()
                if text:
                    lines.append(text)
        elif lines and time.monotonic() - last > quiet_s:
            break
    return lines


def transact(port, cmd, **kw):
    port.reset_input_buffer()
    port.write((cmd + "\n").encode())
    return read_lines(port, **kw)


def f405_query(port, cmd):
    if port is None:
        return ["(no F405 USB console)"]
    return [l for l in transact(port, cmd) if not l.startswith(("hb", "ina hb"))]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--c3")
    ap.add_argument("--f405")
    ap.add_argument("--burst-s", type=float, default=30.0)
    args = ap.parse_args()

    c3 = serial.Serial(args.c3 or find_port(C3_VIDPID, "C3"), 115200, timeout=0.05)
    f405_dev = args.f405 or find_port(F405_VIDPID, "F405", required=False)
    f4 = serial.Serial(f405_dev, 115200, timeout=0.05) if f405_dev else None
    time.sleep(0.5)
    failures = 0

    print("F405 before:", f405_query(f4, "BUDGET"), f405_query(f4, "C3"))

    checks = [
        ("C3:PING", "C3:PONG"),
        ("C3:INFO", "C3:INFO"),
        ("CMD:PING", "ACK:PONG"),
        ("CMD:ECHO hello Bench", "ACK:ECHO hello Bench"),
        ("CMD:GET OUTPUT", "ACK:OUTPUT CH1=OFF CH2=OFF"),
        ("CMD:GET STATE", "ACK:STATE"),
        ("CMD:GET ILIM CH1", "ACK:ILIM CH1"),
        ("CMD:OUTPUT CH1 ON", "ERR:READONLY"),
        ("PING", "ERR:FORMAT need CMD:"),
    ]
    for cmd, want in checks:
        got = transact(c3, cmd)
        ok = any(l.startswith(want) for l in got)
        failures += not ok
        print(f"{'PASS' if ok else 'FAIL'} {cmd!r} -> {got}")

    sent = matched = 0
    c3.reset_input_buffer()
    deadline = time.monotonic() + args.burst_s
    pending = b""
    while time.monotonic() < deadline:
        c3.write(f"CMD:ECHO burst {sent}\n".encode())
        sent += 1
        time.sleep(0.01)
        pending += c3.read(c3.in_waiting or 0)
    time.sleep(0.5)
    pending += c3.read(c3.in_waiting or 0)
    replies = set(pending.decode(errors="replace").split("\n"))
    matched = sum(1 for i in range(sent) if f"ACK:ECHO burst {i}\r" in replies or f"ACK:ECHO burst {i}" in replies)
    ok = matched == sent
    failures += not ok
    print(f"{'PASS' if ok else 'FAIL'} echo burst {args.burst_s:.0f}s: {matched}/{sent} replies")

    print("F405 after:", f405_query(f4, "BUDGET"), f405_query(f4, "C3"))
    print("F405 outputs:", f405_query(f4, "CMD:GET OUTPUT"))
    print("C3 counters:", transact(c3, "C3:INFO"))
    print("RESULT:", "PASS" if failures == 0 else f"{failures} FAIL")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
