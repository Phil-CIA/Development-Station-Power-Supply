import pathlib
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

from check_f405_loader_app import APP_BASE, RAM_END, check_layout
from check_stm32_size_budget import BudgetCheckError
from test_check_stm32_size_budget import _make_elf


class F405LoaderAppCheckTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.build = pathlib.Path(self.tmp.name)
        self.image = bytearray(32)
        struct.pack_into("<II", self.image, 0, RAM_END, APP_BASE + 9)
        (self.build / "firmware.bin").write_bytes(self.image)
        self.map_text = (
            "Memory Configuration\nFLASH 0x08020000 0x00060000 xr\n"
            "Linker script and memory map\n.isr_vector 0x08020000 0x188\n"
        )
        (self.build / "firmware.map").write_text(self.map_text, encoding="utf-8")
        self.make_elf(APP_BASE)

    def tearDown(self):
        self.tmp.cleanup()

    def make_elf(self, address):
        path = self.build / "firmware.elf"
        _make_elf(path, segments=[{
            "p_offset": 0x100, "p_paddr": address, "p_filesz": len(self.image),
        }])
        elf = bytearray(path.read_bytes())
        elf[0x100:0x100 + len(self.image)] = self.image
        path.write_bytes(elf)

    def test_valid_image(self):
        self.assertEqual(len(self.image), check_layout(self.build))

    def test_rejects_wrong_region_and_vector(self):
        (self.build / "firmware.map").write_text(
            self.map_text.replace("0x00060000", "0x00080000"), encoding="utf-8"
        )
        with self.assertRaises(BudgetCheckError):
            check_layout(self.build)
        (self.build / "firmware.map").write_text(
            self.map_text.replace(".isr_vector 0x08020000", ".isr_vector 0x08000000"),
            encoding="utf-8",
        )
        with self.assertRaises(BudgetCheckError):
            check_layout(self.build)

    def test_rejects_wrong_vectors(self):
        struct.pack_into("<I", self.image, 4, APP_BASE + 8)
        (self.build / "firmware.bin").write_bytes(self.image)
        with self.assertRaises(BudgetCheckError):
            check_layout(self.build)
        struct.pack_into("<II", self.image, 0, RAM_END + 8, APP_BASE + 9)
        (self.build / "firmware.bin").write_bytes(self.image)
        with self.assertRaises(BudgetCheckError):
            check_layout(self.build)

    def test_rejects_elf_outside_slot(self):
        self.make_elf(APP_BASE - 32)
        with self.assertRaises(BudgetCheckError):
            check_layout(self.build)

    def test_rejects_binary_not_matching_elf(self):
        self.image[12] ^= 1
        (self.build / "firmware.bin").write_bytes(self.image)
        with self.assertRaises(BudgetCheckError):
            check_layout(self.build)


if __name__ == "__main__":
    unittest.main()
