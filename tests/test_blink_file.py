#!/usr/bin/env python3
"""blink_file.hpp against nbte/theme_blink.py: the head unit reads what the SDK wrote, and refuses damaged files."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "vendor"))

from nbte import png, theme_blink                                                          # noqa: E402

CXX = shutil.which("c++") or shutil.which("clang++") or shutil.which("g++")


def frame(size, mode, light=None):
    """A dark picture, with one bright pixel at LIGHT."""
    step = theme_blink.CHANNELS[mode]
    pixels = bytearray(size[0] * size[1] * step)
    if light:
        at = (light[1] * size[0] + light[0]) * step
        pixels[at:at + step] = b"\xff" * step
    return png.encode(size[0], size[1], bytes(pixels), mode)


@unittest.skipIf(CXX is None, "no C++ compiler on PATH")
class BlinkFile(unittest.TestCase):
    """The reader of the Themes app on files from the SDK."""

    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.mkdtemp(prefix="blink-")
        cls.program = os.path.join(cls.folder, "blink_host")
        subprocess.check_call([CXX, "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                               "-fno-sanitize-recover=all", os.path.join(HERE, "blink_host.cpp"), "-o", cls.program])
        cls.good = theme_blink.pack([(frame((40, 20), "rgb"), frame((40, 20), "rgb", (39, 19))),
                                     (frame((16, 16), "rgba"), frame((16, 16), "rgba", (0, 15)))])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.folder)

    def read(self, data):
        """The lines the host program prints for DATA."""
        path = os.path.join(self.folder, "file.blink")
        with open(path, "wb") as handle:
            handle.write(data)
        return subprocess.run([self.program, path], capture_output=True, text=True, check=True).stdout.splitlines()

    def test_reads_what_the_sdk_wrote(self):
        self.assertEqual(self.read(self.good), ["pictures 2", "picture 40 20 3", "run 32 0 8 16 0 63 127 191 255",
                                                "picture 16 16 4", "run 0 0 16 16 0 63 127 191 255"])

    def test_refuses_every_cut_file(self):
        for size in list(range(0, 60)) + list(range(60, len(self.good), 97)) + [len(self.good) - 1]:
            self.assertEqual(self.read(self.good[:size]), ["pictures 0"], size)
        self.assertEqual(self.read(self.good + b"x"), ["pictures 0"])

    def test_refuses_numbers_that_do_not_fit(self):
        for at, value in ((4, 2), (8, 9), (12, 5000), (20, 2), (24, 0x7fffffff), (28, 0x00000021), (32, 0xffffffff)):
            damaged = self.good[:at] + struct.pack("<I", value) + self.good[at + 4:]
            self.assertEqual(self.read(damaged), ["pictures 0"], (at, value))


if __name__ == "__main__":
    unittest.main()
