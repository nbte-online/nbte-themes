"""Draws every picture of the Contour theme: thin line icons and height lines of a map, one accent colour.

    python3 examples/themes/contour/draw.py            # from sdk/, rewrites the PNG files next to this script

A starting point for an own theme: change ACCENTS, INK or a drawing function and run it again. Shapes are distance
functions (negative inside), so edges are smooth without any picture library.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))     # the SDK, or the Themes app with its copy of it
sys.path[:0] = [TOP, os.path.join(TOP, "vendor")]

from nbte import png  # noqa: E402

INK = (236, 233, 224)
MUTED = (122, 128, 126)
GROUND = (14, 17, 18)
# Folder of the pictures that carry the accent -> the accent.
ACCENTS = {"amber": (255, 176, 0), "ice": (120, 214, 255), "lime": (184, 240, 60)}
STROKE = 2.4
HORIZON = 354  # the row where the sky picture ends and the floor picture begins


def segment(x, y, ax, ay, bx, by):
    """Distance from a point to a line segment."""
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / ((dx * dx + dy * dy) or 1.0)))
    return math.hypot(x - ax - t * dx, y - ay - t * dy)


def line(points, width=STROKE):
    """A polyline with round joints."""
    pairs = list(zip(points, points[1:]))
    return lambda x, y: min(segment(x, y, *a, *b) for a, b in pairs) - width / 2


def disc(cx, cy, radius):
    """A filled circle."""
    return lambda x, y: math.hypot(x - cx, y - cy) - radius


def ring(cx, cy, radius, width=STROKE):
    """A circle outline."""
    return lambda x, y: abs(math.hypot(x - cx, y - cy) - radius) - width / 2


def arc(cx, cy, radius, start, end, steps=24, squeeze=1.0):
    """Points of an arc in degrees clockwise from 3 o'clock; squeeze narrows it to an ellipse."""
    angles = [math.radians(start + (end - start) * i / steps) for i in range(steps + 1)]
    return [(cx + squeeze * radius * math.cos(a), cy + radius * math.sin(a)) for a in angles]


def box(cx, cy, half_width, half_height, radius):
    """A filled rounded rectangle."""
    def distance(x, y):
        dx, dy = abs(x - cx) - half_width + radius, abs(y - cy) - half_height + radius
        return math.hypot(max(dx, 0), max(dy, 0)) + min(max(dx, dy), 0) - radius
    return distance


def outline(shape, width=STROKE):
    """The edge of a filled shape."""
    return lambda x, y: abs(shape(x, y)) - width / 2


def render(width, height, layers):
    """RGBA PNG of the layers, bottom first; a layer is (distance function, colour, opacity 0..1)."""
    pixels = bytearray()
    for row in range(height):
        for column in range(width):
            red = green = blue = alpha = 0.0
            for shape, colour, opacity in layers:
                cover = max(0.0, min(1.0, 0.5 - shape(column + 0.5, row + 0.5))) * opacity
                if cover:
                    left = alpha * (1 - cover)
                    alpha = cover + left
                    red, green, blue = ((cover * new + left * old) / alpha
                                        for new, old in zip(colour, (red, green, blue)))
            pixels += bytes(int(value + 0.5) for value in (red, green, blue, alpha * 255))
    return png.encode(width, height, bytes(pixels), "rgba")


def terrain(x, y):
    """Height of the invented landscape at a point given in units of the picture's radius."""
    hills = ((-0.25, -0.2, 0.42, 1.0), (0.42, 0.25, 0.33, 0.72), (-0.35, 0.5, 0.28, 0.45), (0.3, -0.55, 0.25, 0.4))
    return sum(top * math.exp(-((x - hx) ** 2 + (y - hy) ** 2) / (size * size)) for hx, hy, size, top in hills)


def height_lines(cx, cy, radius, levels, width):
    """The height lines of the terrain inside a circle, as a distance function."""
    step = 0.5 / radius

    def distance(x, y):
        u, v = (x - cx) / radius, (y - cy) / radius
        if u * u + v * v > 1:
            return 1.0
        here = terrain(u, v)
        slope = math.hypot(terrain(u + step, v) - here, terrain(u, v + step) - here) / step / radius
        nearest = min(abs(here - level) for level in levels)
        return nearest / max(slope, 1e-4) - width / 2
    return distance


def icons(accent):
    """The one-colour icons: name -> layers."""
    pump = box(27, 27, 9, 15, 2)
    house = [(29, 34), (45, 20), (61, 34)]
    return {
        "communication": [(line([(19, 16), (22, 27), (31, 37), (44, 41)], 5.5), accent, 1),
                          (line([(19, 14), (23, 19)], 8), accent, 1), (line([(40, 38), (46, 41)], 8), accent, 1)],
        "connecteddrive": [(ring(32, 27, 17), accent, 1), (line(arc(32, 27, 17, 0, 360, squeeze=0.42), 1.8), accent, 1),
                           (line([(15, 27), (49, 27)], 1.8), accent, 1)],
        "myvehicle": [(line([(10, 34), (12, 26), (21, 24), (28, 16), (42, 16), (49, 25), (54, 28), (54, 34), (49, 34)]),
                       accent, 1), (line([(10, 34), (14, 34)]), accent, 1), (line([(24, 34), (39, 34)]), accent, 1),
                      (ring(19, 35, 4.5), accent, 1), (ring(44, 35, 4.5), accent, 1)],
        "fuel": [(outline(pump), accent, 1), (box(27, 20, 5, 3.5, 1), accent, 1),
                 (line([(36, 27), (41, 27), (41, 37), (46, 37), (46, 22), (40, 15)], 2), accent, 1)],
        "home": [(line(house, 3), accent, 1), (line([(33, 32), (33, 47), (57, 47), (57, 32)], 3), accent, 1)],
        "navigation": [(line([(32, 44), (20, 27)] + arc(32, 22, 12.5, 156, 384) + [(32, 44)]), accent, 1),
                       (disc(32, 22, 4), accent, 1)],
    }


def accent_pictures(accent):
    """The pictures with a second colour: name -> (width, height, layers). Icons are in the accent, details in INK."""
    levels = [0.12 + 0.11 * i for i in range(8)]
    globe = [(disc(189, 180, 142), GROUND, 0.92), (height_lines(189, 180, 140, levels[:-2], 1.8), MUTED, 1),
             (height_lines(189, 180, 140, levels[-2:], 2.6), accent, 1), (ring(189, 180, 141, 2), INK, 0.9)]
    record = [(box(162, 162, 158, 158, 6), GROUND, 1)]
    record += [(ring(162, 162, radius, 1.6), MUTED, 0.75) for radius in range(62, 142, 9)]
    record += [(disc(162, 162, 46), accent, 1), (disc(162, 162, 7), GROUND, 1),
               (line(arc(162, 162, 134, -62, -20), 4), INK, 0.9)]
    dial = [(disc(100, 127, 84), GROUND, 0.92), (ring(100, 127, 84, 2), MUTED, 1),
            (ring(100, 127, 74, 1.4), MUTED, 0.6), (line(arc(100, 127, 84, -130, -50), 5), accent, 1)]
    return {
        "media": (63, 54, [(line([(26, 38), (26, 17), (44, 13), (44, 34)]), accent, 1),
                           (line([(26, 23), (44, 19)]), accent, 1), (disc(22, 38, 5), INK, 1),
                           (disc(40, 34, 5), INK, 1)]),
        "notifications": (63, 54, [(outline(box(31, 28, 16, 13, 4)), accent, 1),
                                   (line([(22, 25), (34, 25)], 2), accent, 1),
                                   (line([(22, 32), (40, 32)], 2), accent, 1), (disc(46, 16, 6), INK, 1)]),
        "speed": (63, 54, [(line(arc(31, 29, 17, 140, 400)), accent, 1), (line([(31, 29), (40, 18)], 3), INK, 1),
                           (disc(31, 29, 3.4), INK, 1)]),
        "overview": (90, 63, [(box(28, 32, 7, 10, 2), accent, 1), (box(46, 32, 8, 13, 2), INK, 1),
                              (box(64, 32, 7, 10, 2), accent, 1)]),
        "globe": (378, 360, globe),
        "coverframe": (328, 328, [(box(164, 164, 164, 164, 6), GROUND, 1)]),
        "separator": (378, 9, [(box(189, 4.5, 170, 1, 1), accent, 0.9)]),
        "cover": (324, 324, record),
        "dial": (234, 225, dial),
        "arrow": (64, 64, [(line([(24, 14), (42, 32), (24, 50)], 4), accent, 1)]),
        "sidearrow": (64, 128, [(line([(21, 42), (40, 69), (21, 96)], 8), accent, 1)]),
        "sidearrow-pressed": (64, 128, [(line([(21, 42), (40, 69), (21, 96)], 8), mixed(accent, INK, 0.55), 1)]),
    }


def mixed(first, second, part):
    """The colour between two colours; part 0 is the first, 1 the second."""
    part = max(0.0, min(1.0, part))
    return bytes(int(a + (b - a) * part) for a, b in zip(first, second))


def hills(x, y):
    """The land of the background as a height from 0 to 1: a few wide waves, the same picture at every run."""
    return (0.5 + 0.21 * math.sin(x / 173 + 1.3 * math.sin(y / 97)) + 0.17 * math.sin(y / 61 - x / 211 + 0.8)
            + 0.12 * math.sin((x + y) / 83 + 2.1))


def background(accent, top, bottom):
    """Rows TOP to BOTTOM of the 540 rows behind the tiles: a map of height lines, bright above and dim below."""
    width, height, step = 1440, 540, 0.055
    pixels = bytearray()
    for y in range(top, bottom):
        fade = (1 - y / height) ** 0.8
        ground = mixed(GROUND, mixed(GROUND, accent, 0.16), fade)
        for x in range(width):
            here = hills(x, y)
            slope = math.hypot(hills(x + 1, y) - here, hills(x, y + 1) - here) + 1e-6
            level = round(here / step)
            away = abs(here - level * step) / slope
            thick, strength = (1.7, 0.75) if level % 4 == 0 else (1.0, 0.34)
            cover = max(0.0, min(1.0, thick - away)) * strength * (0.3 + 0.7 * fade)
            pixels += mixed(ground, accent, cover)
    return png.encode(width, bottom - top, bytes(pixels), "rgb")


def card(accent):
    """The left half of a big card: title bar and body with a thin frame, crop marks and height lines in the corner."""
    title, body = box(267, 51.5, 200, 35.5, 5), box(267, 279.5, 200, 184.5, 5)
    levels = [0.12 + 0.11 * i for i in range(8)]
    corner = height_lines(67, 464, 150, levels, 1.4)

    def inside(x, y):
        """The height lines, cut to the body."""
        return max(corner(x, y), body(x, y))

    marks = [line([(58, 30), (58, 8), (84, 8)], 2), line([(58, 446), (58, 473), (88, 473)], 2)]
    deep, bar = mixed(GROUND, accent, 0.07), mixed(GROUND, accent, 0.24)
    layers = [(title, bar, 0.96), (body, deep, 0.93), (inside, accent, 0.28), (outline(title, 2), accent, 0.9),
              (outline(body, 2), accent, 0.55)] + [(mark, INK, 0.9) for mark in marks]
    return render(256, 512, layers)


def save(folder, name, data):
    """Writes one picture under the theme folder."""
    os.makedirs(os.path.join(HERE, folder), exist_ok=True)
    with open(os.path.join(HERE, folder, name + ".png"), "wb") as handle:
        handle.write(data)


def tile_glow(accent):
    """The light at the bottom of the tile in focus: the accent, stronger towards the last row."""
    size, pixels = 32, bytearray()
    for y in range(size):
        level = (y / (size - 1)) ** 1.6
        pixels += bytes([int(channel * level) for channel in accent] + [int(130 * level)]) * size
    return png.encode(size, size, bytes(pixels), "rgba")


def main():
    """Draws the whole theme."""
    sizes = {"home": (90, 63), "navigation": (64, 54)}
    # Black and transparent pictures: the stock horizon has a bright line and a light that would cut the sky in two.
    save("", "horizon", png.encode(512, 2, bytes(512 * 2 * 3), "rgb"))
    save("", "horizon-soft", png.encode(512, 2, bytes(512 * 2 * 4), "rgba"))
    save("", "horizon-light", png.encode(32, 2, bytes(32 * 2 * 3), "rgb"))
    save("", "glow", png.encode(128, 128, bytes(128 * 128 * 3), "rgb"))
    save("", "reflection", png.encode(256, 64, bytes(256 * 64 * 4), "rgba"))
    save("", "reflection-focus", png.encode(256, 128, bytes(256 * 128 * 4), "rgba"))
    for folder, accent in ACCENTS.items():
        for name, layers in icons(accent).items():
            save(folder, name, render(*sizes.get(name, (63, 54)), layers))
        for name, (width, height, layers) in accent_pictures(accent).items():
            save(folder, name, render(width, height, layers))
        save(folder, "floor", background(accent, HORIZON, 540))
        save(folder, "sky", background(accent, 0, HORIZON))
        save(folder, "card", card(accent))
        save(folder, "tileglow", tile_glow(accent))


if __name__ == "__main__":
    main()
