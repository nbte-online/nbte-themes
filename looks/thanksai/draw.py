"""Draws every picture of the thanksAi theme.

    /usr/bin/python3 draw.py [name ...]        # writes the pictures next to this script

The idea: the screen is one painted body panel of a car in a studio. A single wide lamp above it makes the highlights
and the two crisp character lines; the cards are graphite plates in front of it. The only colour is turquoise, the
colour of the marker lamps of cars that drive themselves, and it stands where the focus is.
"""
import math
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT = os.path.dirname(os.path.abspath(__file__))
LAMP, INK, GRAPHITE = (60, 224, 204), (238, 243, 241), (22, 27, 29)
# Silver paint from full shade to full light: cool in the shade, warm in the light.
PAINT = [(0, (12, 16, 18)), (.25, (43, 50, 53)), (.5, (97, 104, 105)), (.75, (163, 166, 163)), (1, (230, 227, 219))]
SCALE = 4                                            # supersampling of the drawn shapes


def clamp(value, low=0.0, high=1.0):
    return low if value < low else high if value > high else value


def smooth(low, high, value):
    t = clamp((value - low) / (high - low))
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def paint(tone):
    tone = clamp(tone)
    for (a, first), (b, second) in zip(PAINT, PAINT[1:]):
        if tone <= b:
            return lerp(first, second, (tone - a) / (b - a))
    return PAINT[-1][1]


def dither(colour):
    noise = random.random()                      # one value for the three channels: no coloured grain
    return tuple(int(clamp(c + noise, 0, 255)) for c in colour)


def canvas(width, height):
    return Image.new("RGBA", (width * SCALE, height * SCALE), (0, 0, 0, 0))


def down(image):
    """Shrinks with premultiplied alpha, so edges get no dark fringe."""
    return image.convert("RGBa").resize((image.width // SCALE, image.height // SCALE), Image.LANCZOS).convert("RGBA")


# ---------------------------------------------------------------- the body panel
def shoulder(x):
    """Upper character line: low at the left, rising, nearly straight at the right."""
    u = x / 1440
    return 168 - 74 * smooth(-.25, 1.15, u) - 14 * math.sin(math.pi * u)


def sill(x):
    """Lower character line, running the other way: the two lines open towards the left."""
    u = x / 1440
    return 492 - 44 * u - 16 * math.sin(math.pi * u)


def panel_tone(x, y, top, low):
    u = x / 1440
    spread = .62 + .38 * math.exp(-((u - .60) / .42) ** 2)         # the lamp is as long as the car, not endless
    # over the shoulder: darkness of the ceiling, then the lamp, brightest on the line itself
    d = (top - y) / (top - 0.0)
    over = .12 + .86 * spread * math.exp(-(max(d, 0) / .41) ** 2)
    # under it the metal turns away from the lamp and slowly comes back towards the sill
    e = clamp((y - top) / (low - top))
    under = .27 + .06 * math.exp(-e / .10) + .52 * spread * smooth(.05, 1.0, e) ** 1.2
    # under the sill
    g = (y - low) / 90
    below = .17 + .14 * spread * math.exp(-max(g, 0) / .40)
    # both lines are crisp at one end and melt into the metal at the other
    edge = .7 + 46 * (1 - smooth(.02, .50, u)) ** 2
    tone = over + (under - over) * smooth(-edge, edge, y - top)
    edge = .7 + 34 * smooth(.45, 1.0, u) ** 2
    return tone + (below - tone) * smooth(-edge, edge, y - low)


def panel(first, last):
    image = Image.new("RGB", (1440, last - first))
    pixels = image.load()
    for x in range(1440):
        top, low = shoulder(x), sill(x)
        for y in range(first, last):
            near = min(abs(y - top), abs(y - low)) < 3
            tone = sum(panel_tone(x, y + k, top, low) for k in (-.375, -.125, .125, .375)) / 4 if near \
                else panel_tone(x, y, top, low)
            pixels[x, y - first] = dither(paint(tone))
    return image


def sky():
    return panel(0, 354)


def floor():
    return panel(354, 540)


# ---------------------------------------------------------------- plates
def rounded(size, box, radius, scale=SCALE):
    mask = Image.new("L", (size[0] * scale, size[1] * scale), 0)
    ImageDraw.Draw(mask).rounded_rectangle([v * scale for v in box[:2]] + [v * scale - 1 for v in box[2:]],
                                           radius * scale, fill=255)
    return mask.resize(size, Image.LANCZOS)


def card():
    size = (512, 512)
    plate = rounded(size, (67, 16, 445, 464), 12)
    # a tight contact shadow and a wide one, both falling down: the lamp is above
    near = ImageChops.offset(plate, 0, 3).filter(ImageFilter.GaussianBlur(3))
    wide = ImageChops.offset(plate, 0, 12).filter(ImageFilter.GaussianBlur(14))
    shade = ImageChops.lighter(near.point(lambda v: int(v * .42)), wide.point(lambda v: int(v * .50)))
    shade = ImageChops.multiply(shade, Image.new("L", size, 255))
    face = Image.new("RGB", size)
    pixels = face.load()
    for y in range(512):
        for x in range(256):
            t = clamp((y - 16) / 448)
            tone = lerp((33, 38, 40), (22, 27, 29), smooth(0, .8, t))
            colour = dither(tone)
            pixels[x, y] = pixels[511 - x, y] = colour
    # the upper edge is broken by a file and catches the lamp: one bright pixel, no frame
    rim = ImageChops.subtract(plate, ImageChops.offset(plate, 0, 1))
    face.paste((112, 124, 125), mask=rim.point(lambda v: int(v * .8)))
    image = Image.new("RGBA", size, (4, 7, 8, 0))
    image.putalpha(shade)
    face = face.convert("RGBA")
    face.putalpha(plate)
    image.alpha_composite(face)
    return image.crop((0, 0, 256, 512))


# ---------------------------------------------------------------- objects in the same light
def metal(nx, ny):
    """Tone of satin paint whose surface leans by nx, ny (up is negative): the lamp above, a little light from below."""
    return .26 + .70 * smooth(-.75, .85, -ny - .12 * nx * nx) + .10 * smooth(.45, 1.0, ny)


def globe():
    """A ball of body panels: its meridians are the gaps between them, the lamp marks one place."""
    width, height, radius, cx, cy, k = 378, 360, 122, 189, 172, 3
    ball = Image.new("RGBA", (width * k, height * k), (0, 0, 0, 0))
    pixels = ball.load()
    tilt, turn = math.radians(20), math.radians(-14)
    for row in range(int((cy - radius) * k), int((cy + radius) * k) + 1):
        for column in range(int((cx - radius) * k), int((cx + radius) * k) + 1):
            x, y = (column / k - cx) / radius, (row / k - cy) / radius
            r = x * x + y * y
            if r > 1:
                continue
            z = math.sqrt(1 - r)
            # lean the axis towards the viewer and to the side, then read latitude and longitude
            a, b = x * math.cos(turn) - y * math.sin(turn), x * math.sin(turn) + y * math.cos(turn)
            b, c = b * math.cos(tilt) - z * math.sin(tilt), b * math.sin(tilt) + z * math.cos(tilt)
            level = math.sqrt(max(1 - b * b, 1e-6))
            lon, lat = math.degrees(math.atan2(a, c)), math.degrees(math.asin(clamp(b, -1, 1)))
            step = 30
            away = min(abs(lat), abs(abs(lat) - 30), abs(abs(lat) - 60))
            if abs(lat) < 60:                                     # the two caps are one panel each
                away = min(away, abs((lon + step / 2) % step - step / 2) * level)
            away *= math.pi / 180 * radius
            tone = metal(x, y) * (1 - .30 * smooth(.70, 1.0, math.sqrt(r)))
            gap = 1 - smooth(1.0, 1.9, away)
            lip = (1 - smooth(1.9, 3.2, away)) * (1 - gap)
            tone = tone * (1 - .86 * gap) + .07 * lip
            pixels[column, row] = dither(paint(tone)) + (255,)
    image = ball.convert("RGBa").resize((width, height), Image.LANCZOS).convert("RGBA")
    shadow = Image.new("L", (width, height), 0)
    ImageDraw.Draw(shadow).ellipse((cx - 92, 296, cx + 92, 316), fill=170)
    base = Image.new("RGBA", (width, height), (4, 7, 8, 0))
    base.putalpha(shadow.filter(ImageFilter.GaussianBlur(9)))
    base.alpha_composite(image)
    spot = canvas(width, height)
    draw = ImageDraw.Draw(spot)
    for r, colour in ((10, GRAPHITE), (6.5, LAMP)):
        draw.ellipse([v * SCALE for v in (cx + 48 - r, cy + 30 - r, cx + 48 + r, cy + 30 + r)], fill=colour + (255,))
    base.alpha_composite(down(spot))
    return base


def cover():
    """The door speaker: a pressed sheet with holes in the order of sunflower seeds."""
    n, k = 324, SCALE
    sheet = Image.new("RGB", (n, n))
    pixels = sheet.load()
    for y in range(n):
        for x in range(n):
            u, v = (x - 162) / 162, (y - 162) / 162
            pixels[x, y] = dither(paint(.86 - .22 * smooth(-1, 1, v) - .05 * u * u))
    sheet = sheet.resize((n * k, n * k), Image.BICUBIC).convert("RGBA")
    lips, holes = Image.new("L", sheet.size, 0), Image.new("L", sheet.size, 0)
    lip, hole = ImageDraw.Draw(lips), ImageDraw.Draw(holes)
    for i in range(1, 640):
        r = 5.35 * math.sqrt(i)
        angle = i * math.pi * (3 - math.sqrt(5))
        x, y = 162 + r * math.cos(angle), 162 + r * math.sin(angle)
        size = 3.75 - 2.55 * smooth(30, 138, r)
        if r > 136:
            continue
        for draw, shift, grow in ((lip, .9, .5), (hole, 0, 0)):
            q = size + grow
            draw.ellipse([v * k for v in (x - q, y + shift - q, x + q, y + shift + q)], fill=255)
    sheet.paste((236, 232, 223, 255), mask=lips.point(lambda v: int(v * .75)))
    sheet.paste((13, 17, 19, 255), mask=holes)
    sheet = sheet.resize((n, n), Image.LANCZOS)
    sheet.putalpha(rounded((n, n), (0, 0, n, n), 10))
    return sheet


def coverframe():
    image = Image.new("RGBA", (328, 328), (12, 16, 18, 255))
    image.putalpha(rounded((328, 328), (0, 0, 328, 328), 12))
    return image


def dial():
    """The rotary controller from above: a ribbed ring, a dark cap for the number, the lamp at the top."""
    width, height, cx, cy, k = 234, 225, 100, 127, 4
    image = Image.new("RGBA", (width * k, height * k), (0, 0, 0, 0))
    pixels = image.load()
    for row in range(height * k):
        for column in range(width * k):
            x, y = (column + .5) / k - cx, (row + .5) / k - cy
            r = math.hypot(x, y)
            if r > 83:
                continue
            nx, ny = x / (r or 1), y / (r or 1)
            if r > 66:                                            # the ring is round in section
                lean = clamp((r - 74.5) / 8.5, -1, 1)
                tone = metal(nx * lean, ny * lean * .9 - .10) * .95
                angle = math.degrees(math.atan2(y, x))
                rib = abs((angle / 3.0) % 1 - .5) * 2
                if r > 74:
                    tone *= 1 - .50 * smooth(.45, .75, rib)
                colour = paint(tone)
            elif r > 63.5:
                colour = (6, 9, 10)
            else:
                colour = lerp((15, 19, 21), (36, 43, 45), smooth(-60, 62, y))   # hollow: light collects below
            pixels[column, row] = dither(colour) + (255,)
    image = image.convert("RGBa").resize((width, height), Image.LANCZOS).convert("RGBA")
    mark = canvas(width, height)
    ImageDraw.Draw(mark).rounded_rectangle([v * SCALE for v in (cx - 13, cy - 57, cx + 13, cy - 53)], 2 * SCALE,
                                           fill=LAMP + (255,))
    image.alpha_composite(down(mark))
    return image


# ---------------------------------------------------------------- arrows and lines
class Glyph:
    """Solid shapes in INK and LAMP, on a canvas of the picture's own pixels."""

    def __init__(self, width, height):
        self.size = (width, height)
        self.ink, self.lamp = (Image.new("L", (width * SCALE * 2, height * SCALE * 2), 0) for _ in range(2))

    def _draw(self, where):
        return ImageDraw.Draw(self.lamp if where == "lamp" else self.ink), 255

    def box(self, x0, y0, x1, y1, radius=0, where="ink"):
        draw, fill = self._draw(where)
        draw.rounded_rectangle([v * SCALE * 2 for v in (x0, y0, x1, y1)], radius * SCALE * 2, fill=fill)
        return self

    def disc(self, x, y, r, where="ink"):
        draw, fill = self._draw(where)
        draw.ellipse([v * SCALE * 2 for v in (x - r, y - r, x + r, y + r)], fill=fill)
        return self

    def line(self, points, width, where="ink"):
        draw, fill = self._draw(where)
        corners = [(x * SCALE * 2, y * SCALE * 2) for x, y in points]
        draw.line(corners, fill=fill, width=int(width * SCALE * 2), joint="curve")
        for x, y in (points[0], points[-1]):
            self.disc(x, y, width / 2, where)
        return self

    def picture(self, ink=INK, lamp=LAMP):
        image = Image.new("RGBA", self.ink.size, ink + (0,))
        image.putalpha(self.ink)
        top = Image.new("RGBA", self.ink.size, lamp + (0,))
        top.putalpha(self.lamp)
        image.alpha_composite(top)
        return image.convert("RGBa").resize(self.size, Image.LANCZOS).convert("RGBA")


def separator():
    return Glyph(378, 9).box(24, 3.5, 354, 5.5, 1).picture(ink=(84, 97, 99))


def key(width, height, cx, cy, half_width, half_height, reach, stroke, face, sign):
    """A chevron on a graphite key, so it is as clear over the bright paint as over the dark one."""
    g = Glyph(width, height).box(cx - half_width, cy - half_height, cx + half_width, cy + half_height, half_width)
    image = g.picture(ink=face)
    mark = Glyph(width, height).line([(cx - reach * .42, cy - reach), (cx + reach * .58, cy),
                                      (cx - reach * .42, cy + reach)], stroke, "lamp").picture(lamp=sign)
    image.alpha_composite(mark)
    return image


def arrow():
    return key(64, 64, 33, 32, 12, 27, 11, 4, GRAPHITE, LAMP)


def sidearrow():
    return key(64, 128, 31, 69, 21, 44, 16, 5.5, GRAPHITE, LAMP)


def sidearrow_pressed():
    return key(64, 128, 31, 69, 21, 44, 16, 5.5, LAMP, GRAPHITE)


def tileglow():
    """The lamp on the foot of the plate in focus. Colour is scaled with alpha, as in the other themes."""
    image = Image.new("RGBA", (32, 32))
    for y in range(32):
        level = (y / 31) ** 2.4
        for x in range(32):
            image.putpixel((x, y), tuple(int(c * level) for c in LAMP) + (int(52 * level),))
    return image


BLANK = {"horizon": ("RGB", (512, 2)), "horizon-soft": ("RGBA", (512, 2)), "horizon-light": ("RGB", (32, 2)),
         "glow": ("RGB", (128, 128)), "reflection": ("RGBA", (256, 64)), "reflection-focus": ("RGBA", (256, 128))}
DRAWN = {"sky": sky, "floor": floor, "card": card, "globe": globe, "cover": cover, "coverframe": coverframe,
         "dial": dial, "separator": separator, "arrow": arrow,
         "sidearrow": sidearrow, "sidearrow-pressed": sidearrow_pressed, "tileglow": tileglow}


def main():
    os.makedirs(OUT, exist_ok=True)
    for name in sys.argv[1:] or list(DRAWN) + list(BLANK):
        random.seed(name)
        image = Image.new(*BLANK[name]) if name in BLANK else DRAWN[name]()
        image.save(os.path.join(OUT, name + ".png"), optimize=True)


if __name__ == "__main__":
    main()
