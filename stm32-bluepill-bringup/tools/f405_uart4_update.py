#!/usr/bin/env python3
"""Transfer a relocated F405 image via the C3 text bridge (bench use only)."""

import argparse
import pathlib
import secrets
import struct
import sys
import time
import zlib

APP_BASE = 0x08020000
APP_SIZE = 0x60000
RAM_BASE = 0x20000000
RAM_END = 0x20020000
MAX_PAYLOAD = 32
STATUS, BEGIN, DATA, COMMIT, BOOT = 1, 2, 3, 4, 5


def encode_frame(sequence: int, opcode: int, payload: bytes = b"") -> bytes:
    if not 0 <= sequence <= 0xFFFFFFFF or not 0 <= opcode <= 0xFF or len(payload) > MAX_PAYLOAD:
        raise ValueError("invalid frame fields")
    prefix = f"UPD1:{sequence:08X}:{opcode:02X}:{payload.hex().upper()}".encode("ascii")
    return prefix + f":{zlib.crc32(prefix):08X}\n".encode("ascii")


def decode_frame(line: bytes) -> tuple[int, int, bytes]:
    line = line.rstrip(b"\r\n")
    if len(line) > 90:
        raise ValueError("oversized frame")
    fields = line.split(b":")
    if (len(fields) != 5 or fields[0] != b"UPD1" or len(fields[1]) != 8 or
            len(fields[2]) != 2 or len(fields[3]) % 2 or len(fields[4]) != 8):
        raise ValueError("malformed frame")
    for field in fields[1:]:
        if any(c not in b"0123456789ABCDEF" for c in field):
            raise ValueError("noncanonical hexadecimal")
    prefix = line[:-(len(fields[4]) + 1)]
    if zlib.crc32(prefix) != int(fields[4], 16):
        raise ValueError("frame checksum mismatch")
    return int(fields[1], 16), int(fields[2], 16), bytes.fromhex(fields[3].decode("ascii"))


def image_header(image: bytes) -> bytes:
    if not 8 <= len(image) <= APP_SIZE:
        raise ValueError("image does not fit the active slot")
    stack, reset = struct.unpack_from("<II", image)
    reset_address = reset & ~1
    if not RAM_BASE < stack <= RAM_END or stack & 7:
        raise ValueError("invalid initial stack pointer")
    if not reset & 1 or not APP_BASE + 8 <= reset_address <= APP_BASE + len(image) - 2:
        raise ValueError("reset vector is not Thumb code in the relocated image")
    return struct.pack("<IIIII", 1, 0x405, APP_BASE, len(image), zlib.crc32(image))


class UpdateError(RuntimeError):
    pass


class Sender:
    def __init__(self, port, sequence: int):
        self.port = port
        self.sequence = sequence

    def request(self, opcode: int, payload: bytes = b"", timeout: float = 15,
                attempts: int = 3) -> bytes:
        sequence = self.sequence
        self.sequence = (sequence + 1) & 0xFFFFFFFF
        encoded = encode_frame(sequence, opcode, payload)
        for _ in range(attempts):
            self.port.write(encoded)
            self.port.flush()
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                line = self.port.readline()
                if not line.startswith(b"UPD1:"):
                    continue
                try:
                    received_seq, received_opcode, body = decode_frame(line)
                except ValueError:
                    continue
                if received_seq != sequence or received_opcode != (opcode | 0x80):
                    continue
                if not body:
                    raise UpdateError("loader returned an empty response")
                if body[0] != 0:
                    raise UpdateError(f"loader rejected opcode {opcode}: status {body[0]}")
                return body[1:]
        raise UpdateError(f"no valid loader response to opcode {opcode}")

    def enter(self) -> None:
        self.port.write(b"CMD:UPDATE\n")
        self.port.flush()
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            line = self.port.readline().strip()
            if line == b"ACK:UPDATE RESET":
                return
            if line.startswith(b"ERR:"):
                raise UpdateError(f"application refused update entry: {line.decode('ascii', 'replace')}")
        raise UpdateError("application did not confirm update entry")

    def update(self, image: bytes, loader_already: bool = False) -> None:
        header = image_header(image)
        if not loader_already:
            self.enter()
        # A first probe may arrive while the F405 is still resetting. Keep
        # probing through the loader's short boot window and any recovery.
        self.request(STATUS, timeout=1, attempts=120)
        self.request(BEGIN, header, timeout=120)
        for offset in range(0, len(image), 28):
            self.request(DATA, struct.pack("<I", offset) + image[offset:offset + 28])
        self.request(COMMIT, timeout=120)
        status = self.request(STATUS)
        if len(status) != 10:
            raise UpdateError("invalid post-install status")
        phase, valid, size, crc = struct.unpack("<BBII", status)
        if phase != 1 or valid != 1 or size != len(image) or crc != zlib.crc32(image):
            raise UpdateError("installed image was not confirmed active")
        self.request(BOOT, timeout=5, attempts=1)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="C3 USB serial port")
    parser.add_argument("--image", required=True, type=pathlib.Path,
                        help="f405rg_loader_app firmware.bin")
    parser.add_argument("--loader-already", action="store_true",
                        help="loader is already running; do not send application entry command")
    parser.add_argument("--confirm-update", action="store_true",
                        help="acknowledge this erases and rewrites F405 application flash")
    args = parser.parse_args()
    if not args.confirm_update:
        parser.error("this rewrites F405 flash; --confirm-update is required")
    try:
        image = args.image.read_bytes()
        image_header(image)
        import serial
        with serial.Serial(args.port, 115200, timeout=0.25, write_timeout=15) as port:
            Sender(port, secrets.randbits(32)).update(image, args.loader_already)
    except (OSError, ValueError, UpdateError, ImportError) as exc:
        print(f"F405 update failed: {exc}", file=sys.stderr)
        return 1
    print("Loader confirmed installation and accepted the boot request; board operation is unverified.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
