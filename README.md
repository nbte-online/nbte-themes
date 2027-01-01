# Themes — the look of the iDrive menus

Ukrainian: [README.uk.md](README.uk.md)

Pick another look for iDrive on the head unit's own screen: the whole home background, the cards with their title bars
and frames, icons, the focus marker and the menu colours. One action brings the stock look back.

![Sakura and Merry Christmas on the home screen of the emulator](home.png)

![The list of looks and a preview, before anything changes](screen.png)

## Themes

<table>
<tr>
<td width="50%"><img src="looks/aurora/screen.jpg" alt="Aurora" width="100%"><br>
<b>Aurora</b>: green and violet northern lights</td>
<td width="50%"><img src="looks/carbon/screen.jpg" alt="Carbon" width="100%"><br>
<b>Carbon</b>: dark weave with a red accent</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/amber/screen.jpg" alt="Contour amber" width="100%"><br>
<b>Contour amber</b>: thin map lines, drawn by a script</td>
<td width="50%"><img src="looks/contour/ice/screen.jpg" alt="Contour ice" width="100%"><br>
<b>Contour ice</b>: the same lines in ice blue</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/lime/screen.jpg" alt="Contour lime" width="100%"><br>
<b>Contour lime</b>: the same lines in lime</td>
<td width="50%"><img src="looks/hifi/screen.jpg" alt="Hi-Fi" width="100%"><br>
<b>Hi-Fi</b>: loudspeakers, brass and golden sound waves</td>
</tr>
<tr>
<td width="50%"><img src="looks/jdm/screen.jpg" alt="JDM Night" width="100%"><br>
<b>JDM Night</b>: magenta and cyan lights of an expressway at midnight</td>
<td width="50%"><img src="looks/mstripes/screen.jpg" alt="M Stripes" width="100%"><br>
<b>M Stripes</b>: three racing stripes over carbon fibre and titanium</td>
</tr>
<tr>
<td width="50%"><img src="looks/christmas/screen.jpg" alt="Merry Christmas" width="100%"><br>
<b>Merry Christmas</b>: a snowy village, presents and a string of lights</td>
<td width="50%"><img src="looks/racing/screen.jpg" alt="Racing" width="100%"><br>
<b>Racing</b>: red light trails under the pit lane lights</td>
</tr>
<tr>
<td width="50%"><img src="looks/sakura/screen.jpg" alt="Sakura" width="100%"><br>
<b>Sakura</b>: moonlit cherry blossoms on deep plum</td>
<td width="50%"><img src="looks/sunset/screen.jpg" alt="Sunset" width="100%"><br>
<b>Sunset</b>: magenta and orange, eighties style</td>
</tr>
<tr>
<td width="50%"><img src="looks/potuzhna/screen.jpg" alt="Potuzhna" width="100%"><br>
<b>Potuzhna</b> ("mighty"): the Ukrainian flag over a wheat field at night, the state emblem, embroidery, a drawn poster of President Zelenskyy</td>
<td width="50%"><img src="looks/thanksai/screen.jpg" alt="thanksAi" width="100%"><br>
<b>thanksAi</b>: silver bodywork under one studio lamp, frameless graphite cards, a turquoise marker</td>
</tr>
<tr>
<td width="50%"><img src="looks/eifelring/screen.jpg" alt="Eifel Ring" width="100%"><br>
<b>Eifel Ring</b>: a forest race track at dusk with the real lap of the Nordschleife</td>
<td width="50%"><img src="looks/coderain/screen.jpg" alt="Code Rain" width="100%"><br>
<b>Code Rain</b>: columns of invented signs falling on black</td>
</tr>
<tr>
<td width="50%"><img src="looks/shalom/screen.jpg" alt="Shalom" width="100%"><br>
<b>Shalom</b>: golden light over an old city of pale stone, olive branches, the star of David</td>
<td width="50%"><img src="looks/offroad/screen.jpg" alt="Offroad" width="100%"><br>
<b>Offroad</b>: mountains at sundown, a 4x4 with its roof lights on, tracks in the mud</td>
</tr>
<tr>
<td width="50%"><img src="looks/gold/screen.jpg" alt="Gold" width="100%"><br>
<b>Gold</b>: stacks of strapped banknotes, a heap of loose ones, gold bars and notes flying in the air</td>
<td width="50%"><img src="looks/shalomgold/screen.jpg" alt="Shalom Gold" width="100%"><br>
<b>Shalom Gold</b>: Jerusalem of gold, golden stars of David and a seven-branched lamp</td>
</tr>
<tr>
<td width="50%"><img src="looks/neonrain/screen.jpg" alt="Neon Rain" width="100%"><br>
<b>Neon Rain</b>: a wet night street in neon light and a tuned Nissan 350Z</td>
<td width="50%"><img src="looks/autumnrun/screen.jpg" alt="Autumn Run" width="100%"><br>
<b>Autumn Run</b>: low autumn sun, brick works and a wide BMW M3 GTR chased by the police</td>
</tr>
<tr>
<td width="50%"><img src="looks/semnotf80/screen.jpg" alt="semnotf80" width="100%"><br>
<b>semnotf80</b>: a silver and navy BMW M3 F80 with a wide body in a dark garage under white lamps</td>
<td width="50%"><img src="looks/changan/screen.jpg" alt="Changan" width="100%"><br>
<b>Changan</b>: a zinc bucket with Changan painted on it, shot in a studio like a new car, black and white; a joke</td>
</tr>
<tr>
<td width="50%"><img src="looks/jiangshan/screen.jpg" alt="Jiangshan" width="100%"><br>
<b>Jiangshan</b>: blue-green mountains over still water as on an old Chinese scroll, cranes, a red sun, jade and gold</td>
<td width="50%"></td>
</tr>
</table>

The lap outline of Eifel Ring is map data © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors,
available under the Open Database License.

The car in the My Vehicle card of semnotf80 is not part of the theme: it is a separate picture,
[`looks/semnotf80/hero.png`](looks/semnotf80/hero.png), which the HeroSwap app puts there.

These are pictures of the emulator's screen, with all six cards of the home screen. The small icons beside the titles
are the head unit's own: a theme only gives their colour, and the app paints the files of your unit when it applies the
theme. The sources of the rest are in `looks/`; `tools/draw_shapes.py` draws the arrows and separators.
The format of a theme and how to make one:
[themes.md](https://github.com/nbte-online/nbte-sdk/blob/main/docs/themes.md); Contour is the example to start from.
Deck, Engine Monitor and Telegram take the accent colour of the theme too.

Four of them come with the app: Sakura, Eifel Ring, M Stripes and Contour ice (4.6 MB together, instead of 28 MB for
all). An update from a version that brought other looks (Contour amber and lime, Potuzhna, thanksAi) leaves them on the
unit.

The others are packages of their own, 1 to 3 MB each: press **More themes** in the app to get them over the car's
internet (Themes 0.3.6 with App Installer 1.6.51 or newer), or use Add apps in the car, the Themes
page of nbte.online or the computer's installer. They show up in Themes without an iDrive restart.

Own themes go to `/var/opt/themes/packages/` in the flat form:

```bash
cd sdk && python3 -m nbte.theme flat MY_THEME_FOLDER --out OUT    # copy the files of OUT to that folder
```

A theme there wins over a shipped one with the same name. `nbte.theme pack MY_THEME_FOLDER --out DIR` writes the theme as
a package `Theme_<name>.nbtpkg` instead; install it with App Installer or the computer's installer (Themes 0.3.4).

## Status (2026-12-29)

- Host tests cover applying, the next theme, restore, a firmware update, a failed write and a damaged stock copy.
- In the emulator: every theme applied, one theme over another, the stock look back with every file equal to the
  firmware.
- Also in the emulator: a look changes without a restart. Sakura, Carbon, Merry Christmas, Gold and the stock look were
  put on one after another in the running menus.
- Also in the emulator: the row in ConnectedDrive (shown only without Apps) and **Restart iDrive now**.
- Also in the emulator (0.3.6): **More themes** downloads a theme and it appears in the list; an update from 0.3.5 keeps
  the look in use and the looks the app no longer ships.
- Not tried on a car yet: **More themes**, the change without a restart, the coloured sky, the themed cards and the restart
  button were seen in the emulator only.

## How it works

1. Open Themes: it is in the **Apps** list, or in the ConnectedDrive menu when Apps is not installed. Turn the
   controller: the picture beside the list shows the look under the cursor. Press to open it. Nothing changes until
   you press **Use this look**.
2. The menus take the look over in a few seconds. A look put
   on by Themes 0.1.0 needs one restart more: the first change after the update asks for it. When the app
   cannot change the running menus, it shows **Restart iDrive now**: press it, or hold the volume knob for about
   30 seconds.
3. **Stock look** in the same list brings every file back. Removing the app does the same first: App Installer 1.6.46
   or newer (and the installer over SSH) puts the stock look back, and keeps Themes when that fails. With an older App
   Installer choose **Stock look** yourself **before** you remove the app: nothing restores the files after it is gone.

Before the first change the helper (`themes-qnx`) saves a copy of each stock file. It writes a new file next to the old
one, reads it back, renames it and checks it again. If a write fails, it puts the stock files back. Every theme starts
from the stock files, so two themes never mix. The system partition is writable only while files are written. The
coloured sky also needs two shaders: the helper copies them from another folder of the same head unit, so the package
carries no BMW file. The background under the horizon lies on a flat shape, which we made too.

To show a look without a restart the app changes the running menus: it loads the new pictures through the menus' own
code and writes the new colours into their memory. It does so only on the firmware it knows. On another firmware, or
when anything does not match, it touches nothing and asks for a restart.

If a theme was installed from a computer with `asset-tool theme`, restore it there first: otherwise its files would be
saved as the stock ones.

## Owner settings

Everything is in `/var/opt/themes/` and survives an update of the app: `stock/` holds the stock copies, `current.txt`
names the theme in use, `last.log` tells what the last run did.

## Build and test

```bash
./build.sh                          # packages/Themes, and packages/Theme_<name> for the themes outside the app
python3 tests/test_themes.py        # host tests
```

On the unit the helper also runs by hand: `themes-qnx list | apply ID VARIANT | restore | restart`, with `--dry-run`
to see the plan of a change.

## Credits

No third-party code. The pictures of Contour, Potuzhna, thanksAi, Eifel Ring, Code Rain, Shalom, Shalom Gold,
Offroad and Gold are drawn by our own scripts; the large pictures of the other themes were generated with an image
model for this project. The emblem of Potuzhna is the small coat of arms of Ukraine (design by Vasyl Krychevsky, drawn by
Alex Khristov, Wikimedia Commons, public domain); its poster portrait was drawn with an
image model for this project.

## Contact

Questions, ideas, bug reports: info@nbte.online. Install the apps on your car: [nbte.online](https://nbte.online).
