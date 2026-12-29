#!/usr/bin/env python3
"""Host test of themes-qnx: built natively, run against a made-up HMI tree with registries and pictures."""
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(APP, "vendor"))

from nbte import labels, png, theme, theme_package                                          # noqa: E402

MEDIA = theme_package.ROLES["icon.media"].tail
HOME = theme_package.ROLES["button.home"].tail
CURSOR = theme_package.MARKER_SCENES[0]
SKY = theme_package.ROLES["background.sky"]
FLOOR = theme_package.ROLES["background.floor"]


def field(number, data):
    """A length-delimited protobuf field."""
    return bytes([number << 3 | 2, len(data)]) + data


def entry(name, colour=None, rule=()):
    """A registry entry with a colour (alpha, blue, green, red) or with a rule of such colours."""
    body = field(1, field(2, name.encode()) + b"\x10\x00")
    if colour:
        body += b"\x1d" + bytes(colour)
    if rule:
        body += field(4, b"".join(b"\x0a\x05\x25" + bytes(constant) for constant in rule))
    return field(1, body)


REGISTRY = (entry("Highlighted_Active", (255, 0, 157, 255)) + entry("Other", (255, 1, 2, 3))
            + entry("Clock", rule=((255, 9, 9, 9), (128, 8, 8, 8))))


def scene_colour(name, *parts):
    """A named colour of a scene file."""
    return field(1, name.encode()) + b"\x12\x11\x2a\x0f\x0d" + struct.pack("<f", parts[0]) + b"\x15" + struct.pack(
        "<f", parts[1]) + b"\x1d" + struct.pack("<f", parts[2])


SCENE = (b"head" + scene_colour("CO_YELLOW", 1, 0.82, 0.07) + scene_colour("CO_GREY", 0.5, 0.5, 0.5)
         + scene_colour("CO_BLUE", 0.1, 0.2, 0.9) + scene_colour("CO", 0.7, 0.07, 0)
          + scene_colour("CO_BG_L", 0.73, 0.17, 0)
         + scene_colour("CO2", 0.918, 0.2, 0) + b"\x0a\xffCO_CUT")


def picture(size, shade):
    """A one-colour picture with transparency."""
    return png.encode(size[0], size[1], bytes([shade, shade, shade, 200]) * (size[0] * size[1]), "rgba")


def chunk(kind, data):
    """One chunk of a PNG file."""
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def stock_icon(size, colour_type, row_filter, strategy=zlib.Z_DEFAULT_STRATEGY, level=9):
    """A shaded picture as the firmware could have it: any PNG row filter and any way to compress it."""
    step = {0: 1, 2: 3, 4: 2, 6: 4}[colour_type]
    rows = [bytes((x * 5 + y * 3 + channel * 40 + x * y % 7) & 255 for x in range(size[0]) for channel in range(step))
            for y in range(size[1])]
    raw, above = b"", bytes(size[0] * step)
    for row in rows:
        left, corner = bytes(step) + row[:-step], bytes(step) + above[:-step]
        guess = {0: lambda a, b, c: 0, 1: lambda a, b, c: a, 2: lambda a, b, c: b, 3: lambda a, b, c: (a + b) // 2,
                 4: lambda a, b, c: min((a, b, c), key=lambda one: abs(a + b - c - one))}[row_filter]
        raw += bytes([row_filter]) + bytes(
            (value - guess(*near)) & 255 for value, *near in zip(row, left, above, corner))
        above = row
    packer = zlib.compressobj(level, zlib.DEFLATED, 15, 9, strategy)
    header = struct.pack(">IIBBBBB", *size, 8, colour_type, 0, 0, 0)
    data = packer.compress(raw) + packer.flush()
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"tEXt", b"by\0us") + chunk(b"IDAT", data[:50])
            + chunk(b"IDAT", data[50:]) + chunk(b"IEND", b""))


class ThemesTest(unittest.TestCase):
    """Apply, change, restore, and what happens when something goes wrong."""

    @classmethod
    def setUpClass(cls):
        cls.build = tempfile.mkdtemp(prefix="themes-build-")
        cls.program = os.path.join(cls.build, "themes")
        subprocess.check_call(["cc", "-std=c11", "-D_DEFAULT_SOURCE", "-D_DARWIN_C_SOURCE", "-Wall", "-Wextra",
                               "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-I",
                               os.path.join(APP, "vendor", "nbte", "c"), os.path.join(APP, "src", "themes.c"),
                               "-o", cls.program])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.build)

    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix="themes-")
        self.addCleanup(shutil.rmtree, self.folder)
        self.root = os.path.join(self.folder, "ro")
        self.state = os.path.join(self.folder, "state")
        self.themes = os.path.join(self.folder, "themes")
        self.put("common/widget/colorregistry.pbc", REGISTRY)
        self.put("bmw/id6l/widget/colorregistry.pbc", entry("Tile", (255, 5, 5, 5)))
        self.put("common/" + MEDIA, picture((63, 54), 10))
        self.put("bmw/id6l/" + MEDIA, picture((63, 54), 11))
        self.put("bmw/id6l/" + HOME, picture((90, 63), 12))
        self.put("bmw/id6l/widget/scene.pbx", b"not ours")
        self.stock = self.tree()
        self.make_theme("Amber", {"icon.media": (63, 54), "button.home": (90, 63)},
                        {"Highlighted_Active": "#FFB000", "Clock/2": "#010203", "Tile": "#AABBCCDD"},
                        {"red": {"colours": {"Highlighted_Active": "#FF0000"}}})
        self.make_theme("Plain", {"icon.media": (63, 54)}, {"Other": "#102030"}, {})

    def put(self, path, data):
        """A file of the made-up HMI tree."""
        path = os.path.join(self.root, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as handle:
            handle.write(data)

    def tree(self):
        """Every file of the HMI tree with its content."""
        found = {}
        for folder, _, names in os.walk(self.root):
            for name in names:
                path = os.path.join(folder, name)
                with open(path, "rb") as handle:
                    found[os.path.relpath(path, self.root)] = handle.read()
        return found

    def make_theme(self, name, pictures, colours, variants, **more):
        """Writes a theme in the flat form; the pictures are one shade per theme."""
        source = tempfile.mkdtemp(dir=self.folder)
        for role, size in pictures.items():
            with open(os.path.join(source, role + ".png"), "wb") as handle:
                handle.write(picture(size, 100 + len(name)))
        package = {"name": name, "colours": colours, "variants": variants,
                   "pictures": {role: role + ".png" for role in pictures}, **more}
        theme_package.write_flat(package, source, self.themes)

    def read(self, name):
        """A text file of the state folder."""
        with open(os.path.join(self.state, name), encoding="utf-8") as handle:
            return handle.read()

    def run_themes(self, *words, restart="true"):
        """Runs the program; returns the exit code and the lines for the screen."""
        places = ["--root", self.root, "--state", self.state, "--themes", self.themes]
        run = subprocess.run([self.program, *words, *places],
                             capture_output=True, text=True, check=False,
                             env=dict(os.environ, THEMES_MOUNT_RW="true", THEMES_MOUNT_RO="true",
                                      THEMES_RESTART=restart))
        self.assertNotIn("Sanitizer", run.stderr)
        lines = self.read("ui.txt")
        self.assertEqual(self.read("state.txt"), "error\n" if run.returncode else "ok\n", run.stdout)
        if labels.available():
            for line in lines.splitlines():
                self.assertTrue(labels.fits(line), "cut on the screen: %r" % line)
        return run.returncode, lines

    def test_a_theme_goes_on_and_comes_off(self):
        code, lines = self.run_themes("apply", "amber", "red")
        self.assertEqual((code, "Restart" in lines), (0, True), lines)
        after = self.tree()
        wanted, applied, _ = theme.apply_theme(REGISTRY, {"Highlighted_Active": "#FF0000", "Clock/2": "#010203"})
        self.assertEqual((after["common/widget/colorregistry.pbc"], len(applied)), (wanted, 2))
        self.assertEqual(after["bmw/id6l/widget/colorregistry.pbc"], entry("Tile", (0xDD, 0xCC, 0xBB, 0xAA)))
        for path in ("common/" + MEDIA, "bmw/id6l/" + MEDIA):
            self.assertEqual(after[path], picture((63, 54), 105))
        self.assertEqual(after["bmw/id6l/widget/scene.pbx"], b"not ours")
        self.assertEqual(sorted(after), sorted(self.stock))
        self.assertEqual(self.read("current.txt"), "amber\tred\tAmber red\n")
        self.assertIn("nothing to change", self.run_themes("apply", "amber", "red")[1])
        self.assertEqual(self.run_themes("restore")[0], 0)
        self.assertEqual(self.tree(), self.stock)
        self.assertEqual(self.read("current.txt"), "")

    def test_the_restart_runs_once_and_tells_when_the_unit_stays_on(self):
        mark = os.path.join(self.state, "restarted")
        code, lines = self.run_themes("restart", restart="echo yes >> '%s'" % mark)
        self.assertEqual((code, self.read("restarted")), (1, "yes\n"))
        self.assertIn("volume knob", lines)
        self.assertEqual(self.tree(), self.stock)

    def test_the_next_theme_starts_from_stock(self):
        self.run_themes("apply", "amber", "base")
        self.assertEqual(self.run_themes("apply", "plain", "base")[0], 0)
        after = self.tree()
        self.assertEqual(after["common/widget/colorregistry.pbc"], theme.apply_theme(REGISTRY, {"Other": "#102030"})[0])
        self.assertEqual(after["bmw/id6l/" + HOME], self.stock["bmw/id6l/" + HOME])
        self.run_themes("restore")
        self.assertEqual(self.tree(), self.stock)

    def test_the_marker_takes_the_colour_of_the_theme(self):
        self.put("bmw/id6l/" + CURSOR, SCENE)
        self.make_theme("Rose", {}, {}, {}, marker="#FF8FB8")
        self.assertEqual(self.run_themes("apply", "rose", "base")[0], 0)
        wanted, changed = theme.apply_marker(SCENE, "#FF8FB8")
        self.assertEqual((self.tree()["bmw/id6l/" + CURSOR], changed), (wanted, 4))
        self.assertIn(scene_colour("CO_GREY", 0.5, 0.5, 0.5), wanted)
        self.run_themes("apply", "plain", "base")
        self.assertEqual(self.tree()["bmw/id6l/" + CURSOR], SCENE)

    def test_two_stock_colours_never_become_the_same_one(self):
        scene = b"".join(scene_colour("CO_%d" % step, 1, step / 100, 0) for step in range(60))
        found = theme.SCENE_COLOUR.findall(theme.apply_marker(scene, "#FF0000")[0])
        self.assertEqual(len({colour[2:] for colour in found}), 60)
        for colour in found:
            red, green, blue = (struct.unpack("<f", part)[0] for part in colour[2:])
            self.assertAlmostEqual(red, 1, 5)
            self.assertLess(max(green, blue), 0.00001)

    def test_the_changes_are_listed_for_the_running_hmi(self):
        self.put("bmw/id6l/" + CURSOR, SCENE)
        self.make_theme("Rose", {"icon.media": (63, 54)}, {"Highlighted_Active": "#112233", "Clock/2": "#445566"}, {},
                        marker="#FF8FB8")
        self.run_themes("apply", "rose", "base")
        there = self.read("live.txt").splitlines()
        self.assertIn("colour Highlighted_Active 112233", there)
        self.assertIn("colour Clock/2 445566", there)
        self.assertIn("file common/" + MEDIA, there)
        markers = [line.split()[1:] for line in there if line.startswith("marker ")]
        self.assertEqual(len(markers), 4)
        self.assertIn(["%08x" % struct.unpack("<I", struct.pack("<f", part))[0] for part in (1, 0.82, 0.07)],
                      [marker[:3] for marker in markers])
        self.run_themes("apply", "rose", "base")
        self.assertEqual(self.read("live.txt"), "")
        self.run_themes("restore")
        back = self.read("live.txt").splitlines()
        self.assertIn("colour Highlighted_Active FF9D00", back)
        self.assertEqual(sorted(line.split()[1:] for line in back if line.startswith("marker ")),
                         sorted(marker[3:] + marker[:3] for marker in markers))

    def test_the_program_and_the_sdk_name_the_same_scenes(self):
        with open(os.path.join(APP, "src", "themes.c"), encoding="utf-8") as handle:
            found = re.findall(r'"(widgetasset/[\w/]+/scene\.pbx)"', handle.read())
        self.assertEqual(tuple(found), theme_package.MARKER_SCENES)

    def test_the_list_marks_the_theme_in_use(self):
        self.run_themes("apply", "amber", "red")
        self.assertEqual(self.run_themes("list")[0], 0)
        rows = sorted(line.split("\t")[:4] for line in self.read("list.txt").splitlines())
        self.assertEqual(rows, [["amber", "base", "Amber", "0"], ["amber", "red", "Amber red", "1"],
                                ["plain", "base", "Plain", "0"]])

    def test_themes_of_other_packages_are_listed(self):
        """The program in its plug-in folder finds the folders Theme_* next to it; the first theme of an id counts."""
        plugins = os.path.join(self.folder, "Plugins")
        program = os.path.join(plugins, "Themes", "themes-qnx")
        shutil.copytree(self.themes, os.path.join(plugins, "Theme_extra"))
        shutil.copytree(self.themes, os.path.join(plugins, "Unrelated"))
        self.themes = os.path.join(plugins, "Themes")
        self.make_theme("Plain", {}, {"Other": "#102030"}, {}, about="Shipped")
        shutil.copy(self.program, program)

        def run(*words):
            """The program without --themes, as the unit starts it."""
            subprocess.run([program, *words, "--root", self.root, "--state", self.state], check=True,
                           capture_output=True, env=dict(os.environ, THEMES_MOUNT_RW="true", THEMES_MOUNT_RO="true",
                                                         THEMES_RESTART="true"))

        run("list")
        rows = [line.split("\t")[:2] for line in self.read("list.txt").splitlines()]
        self.assertEqual(sorted(rows), [["amber", "base"], ["amber", "red"], ["plain", "base"]])
        run("apply", "amber", "red")
        self.assertNotEqual(self.tree(), self.stock)
        shutil.rmtree(os.path.join(plugins, "Theme_extra"))         # removed while in use: still shown, still undone
        run("list")
        self.assertIn("amber\tred\tAmber red\t1", self.read("list.txt"))
        run("restore")
        self.assertEqual(self.tree(), self.stock)

    def test_an_update_keeps_the_looks_the_app_no_longer_ships(self):
        """0.3.6 ships Contour only as "ice". An update leaves the files of the version before it (Deck and the
        installer both do), so the other variants and themes stay in the list, in use or not, and go on again."""
        self.make_theme("Amber", {"icon.media": (63, 54), "button.home": (90, 63)}, {"Highlighted_Active": "#FFB000"},
                        {"red": {"colours": {"Highlighted_Active": "#FF0000"}}})
        self.run_themes("apply", "plain", "base")
        source = tempfile.mkdtemp(dir=self.folder)
        with open(os.path.join(source, "new.png"), "wb") as handle:
            handle.write(picture((63, 54), 77))
        theme_package.write_flat({"name": "Amber", "pictures": {"icon.media": "new.png"},
                                  "variants": {"red": {"colours": {"Tile": "#00FF00"}}}}, source, self.themes, "red")
        self.assertEqual(self.run_themes("list")[0], 0)
        rows = sorted(line.split("\t")[:4] for line in self.read("list.txt").splitlines())
        self.assertEqual(rows, [["amber", "base", "Amber", "0"], ["amber", "red", "Amber red", "0"],
                                ["plain", "base", "Plain", "1"]])
        seen = []
        for variant in ("base", "red"):
            self.assertEqual(self.run_themes("apply", "amber", variant)[0], 0)
            seen.append(self.tree()["bmw/id6l/" + MEDIA])
        self.assertEqual(len({self.stock["bmw/id6l/" + MEDIA], *seen}), 3)    # each with its own picture
        self.run_themes("restore")
        self.assertEqual(self.tree(), self.stock)

    def test_a_pack_that_still_names_blinking_lights_works(self):
        """Merry Christmas 1.0.1 names a file for them; Themes no longer has the feature."""
        with open(os.path.join(self.themes, "plain--base.theme"), "a", encoding="utf-8") as handle:
            handle.write("blink\tplain--base.blink\n")
        self.assertEqual(self.run_themes("apply", "plain", "base")[0], 0)
        self.run_themes("list")
        self.assertEqual({len(line.split("\t")) for line in self.read("list.txt").splitlines()}, {5})

    def test_a_firmware_update_becomes_the_new_stock(self):
        self.run_themes("apply", "amber", "base")
        fresh = {"common/widget/colorregistry.pbc": REGISTRY + entry("New", (255, 7, 7, 7)),
                 "bmw/id6l/widget/colorregistry.pbc": self.stock["bmw/id6l/widget/colorregistry.pbc"],
                 "common/" + MEDIA: picture((63, 54), 77), "bmw/id6l/" + MEDIA: self.stock["bmw/id6l/" + MEDIA],
                 "bmw/id6l/" + HOME: self.stock["bmw/id6l/" + HOME]}
        for path, data in fresh.items():
            self.put(path, data)
        self.assertIn("update removed", self.run_themes("list")[1])
        self.assertNotIn("\t1\t", self.read("list.txt"))
        updated = self.tree()
        self.assertEqual(self.run_themes("apply", "amber", "base")[0], 0)
        self.assertNotEqual(self.tree(), updated)
        self.run_themes("restore")
        self.assertEqual(self.tree(), updated)

    def test_a_failed_write_puts_stock_back(self):
        self.run_themes("apply", "plain", "base")
        blocked = os.path.join(self.root, "bmw/id6l", HOME + ".new")
        os.makedirs(blocked)
        code, lines = self.run_themes("apply", "amber", "base")
        self.assertEqual((code, "going back to stock" in lines), (1, True), lines)
        os.rmdir(blocked)
        self.assertEqual(self.tree(), self.stock)
        self.assertEqual(self.read("current.txt"), "")

    def test_a_damaged_stock_copy_is_never_used(self):
        self.run_themes("apply", "amber", "base")
        before = self.tree()
        copies = os.path.join(self.state, "stock")
        name = next(name for name in os.listdir(copies) if name.endswith("home_icon.png"))
        with open(os.path.join(copies, name), "ab") as handle:
            handle.write(b"x")
        self.assertEqual(self.run_themes("apply", "plain", "base"), (1, "No stock copy, nothing changed\n"))
        self.assertEqual(self.tree(), before)
        code, lines = self.run_themes("restore")
        self.assertEqual((code, "1 files have no good stock copy" in lines), (1, True), lines)
        self.assertEqual(self.tree(), dict(self.stock, **{"bmw/id6l/" + HOME: before["bmw/id6l/" + HOME]}))

    def test_restore_without_any_stock_copy_is_an_error(self):
        self.run_themes("apply", "amber", "base")
        before = self.tree()
        copies = os.path.join(self.state, "stock")
        os.rename(copies, copies + ".away")
        code, lines = self.run_themes("restore")[:2]
        self.assertEqual((code, "have no good stock copy" in str(lines), self.tree()), (1, True, before), lines)
        shutil.rmtree(copies, ignore_errors=True)
        os.rename(copies + ".away", copies)
        self.assertEqual(self.run_themes("restore")[0], 0)
        self.assertEqual(self.tree(), self.stock)

    def test_a_picture_of_another_size_is_left_out(self):
        self.put("bmw/id6l/" + HOME, picture((80, 60), 12))
        code, lines = self.run_themes("apply", "amber", "base")
        self.assertEqual((code, "1 pictures do not fit" in lines), (0, True), lines)
        self.assertEqual(self.tree()["bmw/id6l/" + HOME], picture((80, 60), 12))

    def make_tint(self, colour="#FF8020"):
        """A theme that only gives the media icon and the home button a colour."""
        theme_package.write_flat({"name": "Tint", "colours": {}, "pictures": {
            "icon.media": colour, "button.home": colour}}, self.folder, self.themes)

    def test_the_stock_icons_get_the_colour_of_the_theme(self):
        self.make_tint()
        for number, (colour_type, row_filter, how) in enumerate([
                (4, 0, {}), (4, 1, {"strategy": zlib.Z_FIXED}), (4, 4, {}), (6, 2, {}), (6, 3, {"level": 0}),
                (6, 4, {"strategy": zlib.Z_HUFFMAN_ONLY}), (0, 4, {}), (2, 3, {"level": 1})]):
            with self.subTest(number=number):
                icon = stock_icon((63, 54), colour_type, row_filter, **how)
                self.put("common/" + MEDIA, icon)
                code, lines = self.run_themes("apply", "tint", "base")
                self.assertEqual((code, "do not fit" in lines), (0, False), lines)
                self.assertEqual(png.decode(self.tree()["common/" + MEDIA]),
                                 png.decode(theme_package.tinted(icon, "#FF8020")))
                self.assertEqual(self.run_themes("restore")[0], 0)
                self.assertEqual(self.tree()["common/" + MEDIA], icon)

    def test_another_tint_starts_from_the_stock_icon(self):
        self.make_tint()
        self.run_themes("apply", "tint", "base")
        self.make_tint("#20FF80")
        self.assertEqual(self.run_themes("apply", "tint", "base")[0], 0)
        self.assertEqual(png.decode(self.tree()["common/" + MEDIA]),
                         png.decode(theme_package.tinted(self.stock["common/" + MEDIA], "#20FF80")))
        self.assertEqual(self.run_themes("restore")[0], 0)
        self.assertEqual(self.tree(), self.stock)

    def test_a_stock_icon_that_cannot_be_read_stays(self):
        self.make_tint()
        icon = stock_icon((63, 54), 4, 4)
        for damaged in (b"", b"not a picture", icon[:90], icon[:40], icon[:100] + b"\xff" * 60 + icon[160:]):
            with self.subTest(size=len(damaged)):
                self.put("common/" + MEDIA, damaged)
                code, lines = self.run_themes("apply", "tint", "base")
                self.assertEqual((code, "1 pictures do not fit" in lines), (0, True), lines)
                self.assertEqual(self.tree()["common/" + MEDIA], damaged)
                self.run_themes("restore")

    def add_sky(self, with_shader):
        """A unit with a sky, and a theme that has its own; with_shader: the unit has all the shaders it needs."""
        self.put("bmw/id6l/" + SKY.tail, picture((512, 64), 3))
        for number, (target, source) in enumerate(SKY.shader):
            self.put("bmw/id6l/" + target, b"stock shader %d" % number)
            if with_shader or number == 0:
                self.put("bmw/id6l/" + source, b"picture shader %d" % number)
        self.stock = self.tree()
        self.make_theme("Night", {"background.sky": SKY.size}, {}, {})

    def test_a_sky_brings_its_shader_and_both_come_off(self):
        """The sky may be larger than the stock one; the shader is copied inside the unit."""
        self.add_sky(True)
        self.assertEqual(self.run_themes("apply", "night", "base")[0], 0)
        tree = self.tree()
        self.assertEqual(tree["bmw/id6l/" + SKY.tail],
                         theme_package.stored("background.sky", picture(SKY.size, 105)))
        for number, (target, _) in enumerate(SKY.shader):
            self.assertEqual(tree["bmw/id6l/" + target], b"picture shader %d" % number)
        self.assertEqual(self.run_themes("restore")[0], 0)
        self.assertEqual(self.tree(), self.stock)

    def test_a_unit_without_the_shader_keeps_its_sky(self):
        """A sky under the stock shader would be a grey blur, so nothing of it is written."""
        self.add_sky(False)
        self.run_themes("apply", "night", "base")
        self.assertEqual(self.tree(), self.stock)

    def add_floor(self, with_mesh):
        """A unit with a floor, and a theme that has its own; with_mesh: the unit also has the shape under it."""
        self.put("bmw/id6l/" + FLOOR.tail, picture((128, 128), 3))
        if with_mesh:
            self.put("bmw/id6l/" + FLOOR.mesh, b"stock shape")
        self.stock = self.tree()
        self.make_theme("Lake", {"background.floor": FLOOR.size}, {}, {})

    def test_a_floor_brings_its_shape_and_both_come_off(self):
        """The shape in the program is byte for byte the one of the SDK."""
        self.add_floor(True)
        self.assertEqual(self.run_themes("apply", "lake", "base")[0], 0)
        tree = self.tree()
        self.assertEqual(tree["bmw/id6l/" + FLOOR.tail],
                         theme_package.stored("background.floor", picture(FLOOR.size, 104)))
        self.assertEqual(tree["bmw/id6l/" + FLOOR.mesh], theme_package.floor_mesh())
        self.assertEqual(self.run_themes("restore")[0], 0)
        self.assertEqual(self.tree(), self.stock)

    def test_a_unit_without_the_shape_keeps_its_floor(self):
        """On the stock shape the new picture would be one flat colour."""
        self.add_floor(False)
        self.run_themes("apply", "lake", "base")
        self.assertEqual(self.tree(), self.stock)

    def test_the_program_and_the_sdk_agree_on_the_background(self):
        """The names and the size are written down in both."""
        with open(os.path.join(APP, "src", "themes.c"), encoding="utf-8") as handle:
            source = handle.read()
        for text in (SKY.tail, *sum(SKY.shader, ()), FLOOR.tail, FLOOR.mesh):
            self.assertIn('"%s"' % text, source)
        self.assertIn("#define SKY_WIDTH %d\n#define SKY_HEIGHT %d\n" % SKY.size, source)
        self.assertIn("#define FLOOR_WIDTH %d\n#define FLOOR_HEIGHT %d\n" % FLOOR.size, source)

    def test_the_number_moves_to_the_middle_with_a_picture_of_the_theme(self):
        path, field = "common/widget/generated/Spec_ID6L.pbw", lambda left: b"".join(
            struct.pack("<f", value) + bytes(gap) for value, gap in ((159, 21), (117, 23), (left, 22), (49, 9)))
        self.put(path, b"head" + field(75) + b"tail")
        stock = self.tree()
        self.make_theme("Dial", {"picture.notifications": (234, 225)}, {}, {})
        self.assertEqual(self.run_themes("apply", "dial", "base")[0], 0)
        self.assertEqual(self.tree()[path], b"head" + field(91.5) + b"tail")
        self.assertIn("incomplete", self.read("live.txt"))
        self.run_themes("apply", "plain", "base")
        self.assertEqual(self.tree()[path], stock[path])
        self.run_themes("restore")
        self.put(path, field(75) * 2)                              # not the only one: which is it?
        self.assertEqual(self.run_themes("apply", "dial", "base")[0], 0)
        self.assertEqual(self.tree()[path], field(75) * 2)

    def test_only_a_picture_of_the_theme_moves_the_number(self):
        def flat(picture_name):
            return theme_package.flat_text({"name": "Dial", "pictures": {"picture.notifications": picture_name}})
        self.assertIn("layout\tnotifications\n", flat("dial.png"))
        self.assertNotIn("layout", flat("#FF8020"))
        self.assertNotIn("layout", theme_package.flat_text({"name": "Dial", "pictures": {}}))

    def test_a_test_run_and_bad_input_write_nothing(self):
        self.assertIn("5 files would change", self.run_themes("apply", "amber", "base", "--dry-run")[1])
        with open(os.path.join(self.themes, "plain--bad.theme"), "w", encoding="utf-8") as handle:
            handle.write("title\tBad\npicture\tassetDB/../../../etc/x.png\ticon.media.png\n")
        for words in (("plain", "bad"), ("plain", "none"), ("../themes/plain", "base")):
            self.assertEqual(self.run_themes("apply", *words)[0], 1)
        self.assertEqual(self.tree(), self.stock)

    def test_a_damaged_or_missing_pack_keeps_the_stock_pictures(self):
        pack = os.path.join(self.themes, "amber--pictures.tar")
        with open(pack, "rb") as handle:
            data = handle.read()
        for damaged in (data[:520], data[:124] + b"77777777777" + data[135:], b"x" * 100, b"", None):
            os.remove(pack)
            if damaged is not None:
                with open(pack, "wb") as handle:
                    handle.write(damaged)
            self.assertEqual(self.run_themes("apply", "amber", "base")[0], 0)
            self.assertEqual({path: found for path, found in self.tree().items() if path.endswith(".png")},
                             {path: found for path, found in self.stock.items() if path.endswith(".png")})
            with open(pack, "wb") as handle:
                handle.write(data)

    def test_pictures_may_lie_next_to_the_theme(self):
        self.assertEqual(self.run_themes("apply", "amber", "base")[0], 0)
        packed = self.tree()
        self.assertEqual(self.run_themes("restore")[0], 0)
        with tarfile.open(os.path.join(self.themes, "amber--pictures.tar")) as archive:
            for member in archive.getmembers():
                with open(os.path.join(self.themes, member.name), "wb") as handle:
                    handle.write(archive.extractfile(member).read())
        name = os.path.join(self.themes, "amber--base.theme")
        with open(name, encoding="utf-8") as handle:
            lines = [line for line in handle if not line.startswith("pack\t")]
        with open(name, "w", encoding="utf-8") as handle:
            handle.writelines(lines)
        self.assertEqual(self.run_themes("apply", "amber", "base")[0], 0)
        self.assertEqual(self.tree(), packed)


class ShippedLooks(unittest.TestCase):
    """The themes in looks/, the ones build.sh puts into the package."""

    looks = os.path.join(APP, "looks")
    names = sorted(name for name in os.listdir(looks) if not name.startswith("."))      # Finder leaves .DS_Store

    def test_every_look_is_valid(self):
        for name in self.names:
            with self.subTest(name):
                self.assertEqual(theme_package.check(*theme_package.read(os.path.join(self.looks, name))), [])

    def test_the_package_fits_what_deck_installs(self):
        package = os.path.join(os.path.dirname(os.path.dirname(APP)), "packages", "Themes")
        if not os.path.isdir(package):
            self.skipTest("only the monorepo has the built package")
        names = os.listdir(package)
        self.assertLessEqual(len(names), 128)
        self.assertLess(sum(os.path.getsize(os.path.join(package, name)) for name in names), 32 << 20)
        self.assertEqual(sorted(name for name in names if name.endswith(".theme")),
                         ["contour--ice.theme", "eifel-ring--base.theme", "m-stripes--base.theme",
                          "sakura--base.theme"])

    def test_the_app_stays_small_and_every_other_look_is_a_package(self):
        packages = os.path.join(os.path.dirname(os.path.dirname(APP)), "packages")
        if not os.path.isdir(packages):
            self.skipTest("only the monorepo has the built packages")
        folder = os.path.join(packages, "Themes")
        size = sum(os.path.getsize(os.path.join(folder, name)) for name in os.listdir(folder))
        self.assertLess(size, 5 << 20)                        # a car on a slow link: minutes, not half an hour
        packs = [name for name in os.listdir(packages) if name.startswith("Theme_")]
        self.assertEqual(len(packs) + 1, len(self.names))     # Eifel Ring was never a package of its own
        self.assertIn("Theme_contour", packs)                 # its other variants are not in the app


if __name__ == "__main__":
    unittest.main()
