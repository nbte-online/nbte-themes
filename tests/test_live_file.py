#!/usr/bin/env python3
"""live_file.hpp: what the app reads from live.txt, and when it has to ask for a restart instead."""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CXX = shutil.which("c++") or shutil.which("clang++") or shutil.which("g++")
NOTHING = "pictures 0 floor 0 sky 0"
OLD, NEW, OTHER = "3f000001 3f000002 3f000003", "3f100001 3f100002 3f100003", "3f200001 3f200002 3f200003"


@unittest.skipIf(CXX is None, "no C++ compiler on PATH")
class LiveFile(unittest.TestCase):
    """The reader of the Themes app on hand-written lists."""

    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.mkdtemp(prefix="live-")
        cls.program = os.path.join(cls.folder, "live_host")
        subprocess.check_call([CXX, "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                               "-fno-sanitize-recover=all", os.path.join(HERE, "live_host.cpp"), "-o", cls.program])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.folder)

    def read(self, *lines):
        """The lines the host program prints for a list of LINES."""
        path = os.path.join(self.folder, "live.txt")
        with open(path, "w", encoding="ascii") as handle:
            handle.write("".join(line + "\n" for line in lines))
        return subprocess.run([self.program, path], capture_output=True, text=True, check=True).stdout.splitlines()

    def test_reads_every_kind_of_change(self):
        self.assertEqual(self.read("colour Info_Active 0102FF", "marker %s %s" % (OLD, NEW), "file /a/b.png",
                                   "file /a/043744101AA6F4FBfloorShape.rsvi", "file /a/shaders/mat_sky.frag.shd"),
                         ["live", "colour Info_Active 1 2 255", "marker 3f000001 3f100001",
                          "pictures 1 floor 1 sky 1"])
        self.assertEqual(self.read(), ["live", NOTHING])

    def test_the_two_colours_of_a_rule_keep_their_number(self):
        self.assertEqual(self.read("colour Status_Time_Active/1 FF8FB8"),
                         ["live", "colour Status_Time_Active/1 255 143 184", NOTHING])

    def test_pure_red_is_left_alone(self):
        self.assertEqual(self.read("marker 3f800000 00000000 00000000 " + NEW), ["live", NOTHING])

    def test_one_old_colour_with_two_new_ones(self):
        self.assertEqual(self.read("marker %s %s" % (OLD, NEW), "marker %s %s" % (OLD, NEW))[0], "live")
        self.assertEqual(self.read("marker %s %s" % (OLD, NEW), "marker %s %s" % (OLD, OTHER))[0], "restart")

    def test_what_it_cannot_tell_asks_for_a_restart(self):
        for line in ("incomplete", "file /a/scene.pbx", "file /a/noextension", "colour Info_Active", "colour A 12345G",
                     "marker 1 2 3", "colour %s 010203" % ("A" * 64), "file /%s.png" % ("a" * 300), "something else"):
            self.assertEqual(self.read(line)[0], "restart", line)

    def test_a_list_that_is_too_long(self):
        self.assertEqual(self.read(*["colour A%d 010203" % n for n in range(128)])[0], "live")
        self.assertEqual(self.read(*["colour A%d 010203" % n for n in range(129)])[0], "restart")


if __name__ == "__main__":
    unittest.main()
