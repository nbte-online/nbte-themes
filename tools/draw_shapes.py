"""Arrows, separators and glows of the painted themes: the Contour shapes in the colours of each theme.json.

The small icons are not drawn: theme.json gives them a colour, and the head unit paints its own ones.
Run it after a colour change: python3 tools/draw_shapes.py
"""

import json
import sys
from pathlib import Path

APP = Path(__file__).resolve().parent.parent
LOOKS = APP / "looks"
sys.path[:0] = [str(APP / "vendor"), str(LOOKS)]

from contour import draw                                                    # noqa: E402

OWN_SHAPES = ("contour", "thanksai")          # they draw a whole set of their own


def render_shapes(folder):
    """Writes the arrows, the separator and the glow that theme.json of FOLDER names."""
    theme = json.loads((folder / "theme.json").read_text(encoding="utf-8"))
    colours = theme["colours"]
    draw.INK = tuple(bytes.fromhex(colours["Focusable_Active"][1:]))
    accent = tuple(bytes.fromhex(colours["Highlighted_Active"][1:]))
    pictures = draw.accent_pictures(accent)
    for role, filename in theme["pictures"].items():
        if role.startswith(("button.arrow", "line.notifications", "tile.arrow")):
            (folder / filename).write_bytes(draw.render(*pictures[Path(filename).stem]))
        elif role == "tile.glow":
            (folder / filename).write_bytes(draw.tile_glow(accent))


if __name__ == "__main__":
    for package in sorted(LOOKS.glob("*/theme.json")):
        if package.parent.name not in OWN_SHAPES:
            render_shapes(package.parent)
