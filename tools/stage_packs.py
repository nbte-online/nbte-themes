#!/usr/bin/env python3
"""Make a package folder of its own for each theme that does not come with the Themes app.

    python3 tools/stage_packs.py LOOK_FOLDER... --out PACKAGES        PACKAGES/Theme_<name>/ for each

All themes together weigh about 28 MB, which takes a car on a slow link half an hour. The app ships a few light ones,
these packages bring the others one at a time (sdk/nbte/theme_share.py has the format). build.sh runs this.
"""
import argparse
import os
import shutil
import sys

APP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(APP, "vendor"))

from nbte import theme_package, theme_share  # noqa: E402  (the SDK comes from vendor/)


def stage(look, out):
    """Writes the package of the theme in the folder LOOK under OUT -> the package folder."""
    package, folder = theme_package.read(look)
    problems = theme_package.check(package, folder)
    if problems:
        raise theme_package.ThemeError("%s: %s" % (look, "; ".join(problems)))
    target = os.path.join(out, theme_share.pack_name(package))
    shutil.rmtree(target, ignore_errors=True)
    os.makedirs(target)
    for name, data in theme_share.pack_files(package, folder).items():
        with open(os.path.join(target, name), "wb") as handle:
            handle.write(data)
    return target


def main():
    """Command line: see the top of the file."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("looks", nargs="+")
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    for look in args.looks:
        stage(look, args.out)
    print("%d themes staged as packages in %s" % (len(args.looks), args.out))


if __name__ == "__main__":
    main()
