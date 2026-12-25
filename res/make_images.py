#!/usr/bin/env python3
"""Writes Themes_ALL_Images.zip, the image DB of the Themes plugin, into the folder given (default: build).

    58001.png   icon of the "Themes" row in ConnectedDrive: a palette outline in the stock list-icon style
                (nbte.lineicon); imageIdModel 57 in Themes.xml

Every imageId used in Themes.xml must exist here.
"""
import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "vendor"))     # the nbte package (vendor/nbte -> sdk/nbte)
from nbte import lineicon  # noqa: E402

ENTRY_ICON = 58001


def main(argv):
    out = argv[0] if argv else os.path.join(HERE, "..", "build")
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "Themes_ALL_Images.zip")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        entry = zipfile.ZipInfo("%d.png" % ENTRY_ICON, (1980, 1, 1, 0, 0, 0))      # the same bytes at every build
        z.writestr(entry, lineicon.icon_png("palette"), zipfile.ZIP_DEFLATED)
    print("wrote %s" % path)


if __name__ == "__main__":
    main(sys.argv[1:])
