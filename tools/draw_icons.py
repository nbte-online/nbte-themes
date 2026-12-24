"""Line icons of the painted themes: the Contour shapes in the colours of each theme.json.

Run it after a colour change: python3 tools/draw_icons.py
"""

import json
import sys
from pathlib import Path

APP = Path(__file__).resolve().parent.parent
LOOKS = APP / "looks"
sys.path[:0] = [str(APP / "vendor"), str(LOOKS)]

from contour import draw                                                    # noqa: E402

OWN_OVERVIEW = ("christmas", "potuzhna")   # their overview button is a painting of its own


def render_icons(folder):
    """Writes every icon, button, separator and arrow picture that theme.json of FOLDER names."""
    theme = json.loads((folder / "theme.json").read_text(encoding="utf-8"))
    colours = theme["colours"]
    draw.INK = tuple(bytes.fromhex(colours["Focusable_Active"][1:]))
    accent = tuple(bytes.fromhex(colours["Highlighted_Active"][1:]))
    sizes = {"home": (90, 63), "navigation": (64, 54)}
    pictures = draw.accent_pictures(accent)
    for name, layers in draw.icons(accent).items():
        pictures[name] = (*sizes.get(name, (63, 54)), layers)
    for role, filename in theme["pictures"].items():
        if folder.name in OWN_OVERVIEW and role == "button.overview":
            continue
        if role.startswith(("icon.", "button.", "line.notifications", "tile.arrow")):
            (folder / filename).write_bytes(draw.render(*pictures[Path(filename).stem]))
        elif role == "tile.glow":
            (folder / filename).write_bytes(draw.tile_glow(accent))


if __name__ == "__main__":
    for package in sorted(LOOKS.glob("*/theme.json")):
        if package.parent.name != "contour":               # it draws its own, one set per variant
            render_icons(package.parent)
