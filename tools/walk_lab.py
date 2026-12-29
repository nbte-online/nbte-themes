#!/usr/bin/env python3
"""walk_lab.py - what tools/press_check.py needs in the emulator to walk Themes.

  walk_lab.py setup     the stock look and no separate theme packages
  walk_lab.py remove    the same again: the walk applies a look and installs a theme

The walk downloads a theme from nbte.online: the emulator needs the internet and a head unit paired with the site.
"""
import os
import sys

APP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(APP, "vendor"))
from nbte.emu import guest  # noqa: E402

PLUGINS = "/var/opt/hmi/data/ID5/Plugins"


def clean():
    """Stock look, and only the looks the app ships."""
    guest.ssh("%s/Themes/themes-qnx restore; rm -rf %s/Theme_*; "
              "%s/Themes/themes-qnx list" % (PLUGINS, PLUGINS, PLUGINS), capture=True)


if __name__ == "__main__":
    if sys.argv[1:] not in (["setup"], ["remove"]):
        sys.exit(__doc__)
    clean()
