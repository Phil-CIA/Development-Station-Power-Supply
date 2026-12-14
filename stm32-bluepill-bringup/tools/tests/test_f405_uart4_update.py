import pathlib
import struct
import sys
import unittest
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import f405_uart4_update as update


class FakePort:
    def __init__(self):
        self.pending = []
        self.data = bytearray()
        self.header = None
        self.commands = []
        self.drop_data_ack = False

    def write(self, data):
        if data == b"CMD:UPDATE\n":
            self.pending.append(b"ACK:UPDATE RESET\n")
            return
        seq, op, payload = update.decode_frame(data)
        self.commands.append((seq, op, payload))
        body = b"\x00"
        if op == update.BEGIN:
            self.header = struct.unpack("<IIIII", payload)
            self.data.clear()
        elif op == update.DATA:
            offset = struct.unpack_from("<I", payload)[0]
            chunk = payload[4:]
            if offset == len(self.data):
                self.data.extend(chunk)
            else:
                assert self.data[offset:offset + len(chunk)] == chunk
            if self.drop_data_ack:
                self.drop_data_ack = False
                return
        elif op == update.COMMIT:
            assert len(self.data) == self.header[3]
            assert zlib.crc32(self.data) == self.header[4]
        elif op == update.STATUS:
            if self.header:
                body += struct.pack("<BBII", 1, 1, self.header[3], self.header[4])
            else:
                body += struct.pack("<BBII", 0, 0, 0, 0)
        self.pending.append(update.encode_frame(seq, op | 0x80, body))

    def flush(self):
        pass

    def readline(self):
        return self.pending.pop(0) if self.pending else b""


class UpdateSenderTest(unittest.TestCase):
    def image(self):
        image = bytearray(b"\xA5" * 131)
        struct.pack_into("<II", image, 0, update.RAM_END, update.APP_BASE + 9)
        return bytes(image)

    def test_wire_vector_and_invalid_crc(self):
        frame = update.encode_frame(1, 2, bytes([0, 1, 0xFE, 0xFF]))
        self.assertEqual(b"UPD1:00000001:02:0001FEFF:AF9F1260\n", frame)
        self.assertEqual((1, 2, bytes([0, 1, 0xFE, 0xFF])), update.decode_frame(frame))
        with self.assertRaises(ValueError):
            update.decode_frame(frame[:-3] + b"11\n")

    def test_complete_transfer_and_boot(self):
        port = FakePort()
        image = self.image()
        update.Sender(port, 10).update(image)
        self.assertEqual(image, bytes(port.data))
        self.assertEqual([update.STATUS, update.BEGIN] + [update.DATA] * 5 +
                         [update.COMMIT, update.STATUS, update.BOOT],
                         [command[1] for command in port.commands])

    def test_retry_uses_identical_data_frame(self):
        port = FakePort()
        port.drop_data_ack = True
        sender = update.Sender(port, 5)
        sender.request(update.DATA, struct.pack("<I", 0) + b"ABCD", timeout=0.001)
        self.assertEqual(port.commands[0], port.commands[1])
        self.assertEqual(b"ABCD", bytes(port.data))

    def test_invalid_images_rejected_before_io(self):
        image = bytearray(self.image())
        struct.pack_into("<I", image, 4, update.APP_BASE + 8)
        with self.assertRaises(ValueError):
            update.image_header(image)
        with self.assertRaises(ValueError):
            update.image_header(b"")


if __name__ == "__main__":
    unittest.main()
