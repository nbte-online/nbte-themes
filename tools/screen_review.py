#!/usr/bin/env python3
"""screen_review - the Themes screens in the emulator on one picture: the list, one look with its preview.

Emulator only. UiLab opens the app by its plugin name. Nothing is applied: the review stops before "Use this look".

  screen_review.py                 the sheet in work/themes-screen.png
  screen_review.py --out FILE.png
  screen_review.py --check GOLDEN.png   compare with an earlier sheet; exit status 1 and the new one in work/
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "vendor"))

from nbte.emu import screens                                                # noqa: E402

# The first page stops on "Stock look": on "How to" the picture is that of the last row the cursor passed.
PAGES = [
    ("list of looks", ("app", "Themes"), (screens.TOP, "wheel:down wheel:down")),
    ("one look with its preview", None, ("wheel:down", "key:ret")),
]

if __name__ == "__main__":
    screens.menu_review_main(sys.argv[1:], PAGES, "themes-screen", os.path.join(ROOT, "work"))
