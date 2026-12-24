#!/usr/bin/env python3
"""make_stock_preview - the picture of the row "Stock look": our own sketch in the stock colours, no BMW artwork.

  make_stock_preview.py OUT.png      480x280, called by build.sh
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "vendor"))

from nbte import png                                                        # noqa: E402

WIDTH, HEIGHT = 480, 280
BACK, TILE, LINE = (10, 13, 16), (24, 31, 36), (152, 165, 169)
WHITE, FOCUS = (255, 255, 255), (255, 157, 0)
TILE_LEFT = (24, 174, 324)


def draw():
    """RGB pixels: three tiles with a title line and rows, the first one with the orange focus line."""
    pixels = bytearray(bytes(BACK) * (WIDTH * HEIGHT))

    def fill(left, top, width, height, colour):
        for y in range(top, top + height):
            start = (y * WIDTH + left) * 3
            pixels[start:start + width * 3] = bytes(colour) * width

    for number, left in enumerate(TILE_LEFT):
        fill(left, 40, 132, 200, TILE)
        fill(left + 14, 58, 62, 6, WHITE)
        for row, width in enumerate((96, 80, 104)):
            fill(left + 14, 92 + row * 28, width, 4, LINE)
        if number == 0:
            fill(left, 236, 132, 4, FOCUS)
    return bytes(pixels)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as out:
        out.write(png.encode(WIDTH, HEIGHT, draw(), "rgb"))
