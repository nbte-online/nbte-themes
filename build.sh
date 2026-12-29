#!/usr/bin/env bash
# Build Themes (helper + HMI plugin) and stage the plugin folder with the shipped themes. Note: macOS file systems
# are case-insensitive, so the helper is themes-qnx, never "themes" next to the "Themes" library.
set -euo pipefail
cd "$(dirname "$0")"
source vendor/nbte/c/qnx-build.sh
mkdir -p build
qnx_exe build/themes-qnx src/themes.c
qnx_plugin build/Themes libThemes.so src/themes_app.cpp
# The themes that come with the app: four different ones, so that a car on a slow link gets the app in minutes. Every
# other look is a package of its own next to it (Theme_<name>), installed when the owner wants it: Contour whole, with
# the variants the app does not have. Sakura and M Stripes were packages before they came with the app: they stay ones,
# so that a car that has them gets their updates; the lists offer them only there (nbt_eco.shipped_with).
DEFAULT="sakura eifelring mstripes"
rm -rf build/shipped
for theme in $DEFAULT; do
    PYTHONPATH=vendor python3 -m nbte.theme flat "looks/$theme" --out build/shipped > /dev/null
done
PYTHONPATH=vendor python3 -m nbte.theme flat looks/contour --variant ice --out build/shipped > /dev/null
OUT=${1:-../../packages/Themes}
mkdir -p "$OUT"
rm -f "$OUT"/*.theme "$OUT"/*.png "$OUT"/*.tar
cp build/Themes build/themes-qnx res/Themes.xml res/Themes.manifest res/nbtapp.ini "$OUT/"
cp build/shipped/* "$OUT/"
python3 res/make_images.py "$OUT"
python3 tools/make_stock_preview.py "$OUT/stock-preview.png"
sed -n 's/^#define THEMES_VERSION *"\(.*\)"/\1/p' src/themes.c > "$OUT/version.txt"
chmod 755 "$OUT/Themes" "$OUT/themes-qnx"
packs=()
for theme in looks/*/; do
    [[ "$(basename "$theme")" == eifelring ]] || packs+=("$theme")
done
rm -rf "$OUT"/../Theme_*
python3 tools/stage_packs.py "${packs[@]}" --out "$OUT/.."
echo "staged in $OUT"
