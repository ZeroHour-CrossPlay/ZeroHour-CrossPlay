import contextlib
import importlib.util
import io
import struct
import sys
import tempfile
import unittest
import zipfile
import zlib
from pathlib import Path
from unittest import mock

SCRIPT = Path(__file__).resolve().parents[1] / "tooling" / "updatable_zip.py"
spec = importlib.util.spec_from_file_location("updatable_zip", SCRIPT)
updatable_zip = importlib.util.module_from_spec(spec)
spec.loader.exec_module(updatable_zip)

BLOCK = 1 << 16


def stored_block(data, last):
    return struct.pack("<BHH", last, len(data), len(data) ^ 0xFFFF) + data


def buffer_filling_entry():
    """A deflated file whose first 64 KB block unpacks to exactly 64 KB, which the old updater takes for an error."""
    for size in range(1, 200):
        packer = zlib.compressobj(9, zlib.DEFLATED, -15)
        zeros = packer.compress(bytes(size)) + packer.flush(zlib.Z_SYNC_FLUSH)
        if len(zeros) + 5 == size:
            middle, tail = b"x" * (BLOCK - size), b"the end"
            return bytes(size) + middle + tail, zeros + stored_block(middle, 0) + stored_block(tail, 1)
    raise AssertionError("no size fits")


def write_zip(path, name, content, packed):
    crc = zlib.crc32(content)
    common = struct.pack("<HHHHHIIIHH", 20, 0, 8, 0, 33, crc, len(packed), len(content), len(name), 0)
    local = b"PK\x03\x04" + common + name.encode()
    central = b"PK\x01\x02" + struct.pack("<H", 20) + common + struct.pack("<HHHII", 0, 0, 0, 0, 0) + name.encode()
    end = b"PK\x05\x06" + struct.pack("<HHHHIIH", 0, 0, 1, 1, len(central), len(local) + len(packed), 0)
    Path(path).write_bytes(local + packed + central + end)


class UpdatableZipTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = str(Path(folder.name) / "windows-x64-GeneralsXZH.zip")

    def run_script(self):
        with mock.patch.object(sys, "argv", ["updatable_zip.py", self.path]), contextlib.redirect_stdout(io.StringIO()):
            return updatable_zip.main()

    def test_packs_a_zip_again_that_old_versions_cannot_unpack(self):
        content, packed = buffer_filling_entry()
        write_zip(self.path, "GeneralsXZH.exe", content, packed)
        self.assertEqual(updatable_zip.failing_entries(self.path), ["GeneralsXZH.exe"])

        self.assertEqual(self.run_script(), 0)

        self.assertEqual(updatable_zip.failing_entries(self.path), [])
        with zipfile.ZipFile(self.path) as archive:
            self.assertEqual(archive.namelist(), ["GeneralsXZH.exe"])
            self.assertEqual(archive.read("GeneralsXZH.exe"), content)

    def test_leaves_a_good_zip_alone(self):
        with zipfile.ZipFile(self.path, "w", zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("GeneralsXZH.exe", b"game" * 50000)
        before = Path(self.path).read_bytes()
        self.assertEqual(self.run_script(), 0)
        self.assertEqual(Path(self.path).read_bytes(), before)


if __name__ == "__main__":
    unittest.main()
