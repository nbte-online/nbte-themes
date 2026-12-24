# Themes — the look of the iDrive menus

Ukrainian: [README.uk.md](README.uk.md)

Pick another look for iDrive on the head unit's own screen: the whole home background, the cards with their title bars
and frames, icons, the focus marker and the menu colours. One action brings the stock look back.

![Sakura and Merry Christmas on the home screen of the emulator](home.png)

![The list of looks and a preview, before anything changes](screen.png)

## Themes

<table>
<tr>
<td width="50%"><img src="looks/aurora/preview.png" alt="Aurora" width="100%"><br>
<b>Aurora</b>: green and violet northern lights</td>
<td width="50%"><img src="looks/carbon/preview.png" alt="Carbon" width="100%"><br>
<b>Carbon</b>: dark weave with a red accent</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/amber/preview.png" alt="Contour amber" width="100%"><br>
<b>Contour amber</b>: thin map lines, drawn by a script</td>
<td width="50%"><img src="looks/contour/ice/preview.png" alt="Contour ice" width="100%"><br>
<b>Contour ice</b>: the same lines in ice blue</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/lime/preview.png" alt="Contour lime" width="100%"><br>
<b>Contour lime</b>: the same lines in lime</td>
<td width="50%"><img src="looks/hifi/preview.png" alt="Hi-Fi" width="100%"><br>
<b>Hi-Fi</b>: loudspeakers, brass and golden sound waves</td>
</tr>
<tr>
<td width="50%"><img src="looks/jdm/preview.png" alt="JDM Night" width="100%"><br>
<b>JDM Night</b>: magenta and cyan lights of an expressway at midnight</td>
<td width="50%"><img src="looks/mstripes/preview.png" alt="M Stripes" width="100%"><br>
<b>M Stripes</b>: three racing stripes over carbon fibre and titanium</td>
</tr>
<tr>
<td width="50%"><img src="looks/christmas/preview.png" alt="Merry Christmas" width="100%"><br>
<b>Merry Christmas</b>: a snowy village, presents and a string of lights</td>
<td width="50%"><img src="looks/racing/preview.png" alt="Racing" width="100%"><br>
<b>Racing</b>: red light trails under the pit lane lights</td>
</tr>
<tr>
<td width="50%"><img src="looks/sakura/preview.png" alt="Sakura" width="100%"><br>
<b>Sakura</b>: moonlit cherry blossoms on deep plum</td>
<td width="50%"><img src="looks/sunset/preview.png" alt="Sunset" width="100%"><br>
<b>Sunset</b>: magenta and orange, eighties style</td>
</tr>
<tr>
<td width="50%"><img src="looks/potuzhna/preview.png" alt="Потужна" width="100%"><br>
<b>Потужна</b>: the Ukrainian flag over a wheat field at night, the tryzub, embroidery, a golden mace</td>
</tr>
</table>

These are pictures of the emulator's screen. The sources are in `looks/`, and `tools/draw_icons.py` colours the icons.
The format of a theme and how to make one:
[themes.md](https://github.com/nbte-online/nbte-sdk/blob/main/docs/themes.md); Contour is the example to start from.
Deck, Engine Monitor and Telegram take the accent colour of the theme too.

Own themes go to `/var/opt/themes/packages/` in the flat form:

```bash
cd sdk && python3 -m nbte.theme flat MY_THEME_FOLDER --out OUT    # copy the files of OUT to that folder
```

A theme there wins over a shipped one with the same name.

## Status (2026-12-24)

- Host tests cover applying, the next theme, restore, a firmware update, a failed write and a damaged stock copy.
- In the emulator: every theme applied, one theme over another, the stock look back with every file equal to the firmware.
- Not tried on a car yet: the coloured sky and the themed cards were seen in the emulator only.

## How it works

1. Open Themes and turn the controller: the picture beside the list shows the look under the
   cursor. Press to open it. Nothing changes until you press **Use this look**.
2. Restart the head unit: hold the volume knob for about 30 seconds. The menus read their colours only at start.
3. **Stock look** in the same list brings every file back. Do that **before** you remove the app: nothing restores the
   files after it is gone.

Before the first change the helper (`themes-qnx`) saves a copy of each stock file. It writes a new file next to the old
one, reads it back, renames it and checks it again. If a write fails, it puts the stock files back. Every theme starts
from the stock files, so two themes never mix. The system partition is writable only while files are written.
The coloured sky also needs two shaders: the helper copies them from another folder of the same head unit, so the package
carries no BMW file. The background under the horizon lies on a flat shape, which we made too.

If a theme was installed from a computer with `asset-tool theme`, restore it there first: otherwise its files would be
saved as the stock ones.

## Owner settings

Everything is in `/var/opt/themes/` and survives an update of the app: `stock/` holds the stock copies, `current.txt`
names the theme in use, `last.log` tells what the last run did.

## Build and test

```bash
./build.sh                          # packages/Themes
python3 tests/test_themes.py        # host tests
```

On the unit the helper also runs by hand: `themes-qnx list | apply ID VARIANT | restore`, with `--dry-run` to see the
plan.

## Credits

No third-party code or assets. The pictures of Contour and Потужна are drawn by our own scripts; the large pictures of
the other themes were generated with an image model for this project.

## Contact

Questions, ideas, bug reports: info@nbte.online. Install the apps on your car: [nbte.online](https://nbte.online).
