#!/usr/bin/env bash
# Build Themes (helper + HMI plugin) and stage the plugin folder with the shipped themes. Note: macOS file systems
# are case-insensitive, so the helper is themes-qnx, never "themes" next to the "Themes" library.
set -euo pipefail
cd "$(dirname "$0")"
source vendor/nbte/c/qnx-build.sh
mkdir -p build
qnx_exe build/themes-qnx src/themes.c
qnx_plugin build/Themes libThemes.so src/themes_app.cpp
# The themes that come with the app: light ones, so that a car on a slow link gets the app in minutes. Every other
# folder of looks/ becomes a package of its own next to it (Theme_<name>), installed when the owner wants it.
DEFAULT="contour eifelring potuzhna thanksai"
rm -rf build/shipped
for theme in $DEFAULT; do
    PYTHONPATH=vendor python3 -m nbte.theme flat "looks/$theme" --out build/shipped > /dev/null
done
OUT=${1:-../../packages/Themes}
mkdir -p "$OUT"
rm -f "$OUT"/*.theme "$OUT"/*.png "$OUT"/*.tar "$OUT"/*.blink
cp build/Themes build/themes-qnx res/Themes.xml res/Themes.manifest res/nbtapp.ini "$OUT/"
cp build/shipped/* "$OUT/"
python3 res/make_images.py "$OUT"
python3 tools/make_stock_preview.py "$OUT/stock-preview.png"
sed -n 's/^#define THEMES_VERSION *"\(.*\)"/\1/p' src/themes.c > "$OUT/version.txt"
chmod 755 "$OUT/Themes" "$OUT/themes-qnx"
packs=()
for theme in looks/*/; do
    [[ " $DEFAULT " == *" $(basename "$theme") "* ]] || packs+=("$theme")
done
rm -rf "$OUT"/../Theme_*
python3 tools/stage_packs.py "${packs[@]}" --out "$OUT/.."
echo "staged in $OUT"
