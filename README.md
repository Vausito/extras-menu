# Extras Menu

GTA VI single-player mod (VISE plugin), for game v1.0.2.1.

![Extras Menu](screenshots/cover.png)

**Download:** see [Releases](../../releases) (`Extras-Menu-1.0.2.zip`, with checksums).

![Extras in the pause menu](screenshots/extras-in-pause-menu.jpg)

![Keys and buttons](screenshots/hair-control-tab.jpg)

![Numbers](screenshots/trunk-tab.jpg)

![Picking a key by pressing it](screenshots/press-the-key.jpg)

One place for the settings of my mods, inside the game. It adds a native "Extras"
row to the pause menu. Selecting it opens the game's own Settings screen, with one
tab per mod you have installed:

  * Saved Outfits (More Saved Outfits and Rename): rename with any name or not,
    number of saved outfits.
  * Vehicle Trunk (Extended Trunk Outfits): outfits in the trunk, and hats, masks
    and glasses.
  * Hair Control: the keys and controller buttons, on foot and in the wheel. Pick
    one in the list, or select the row and just press the one you want.

These are the game's real switches, sliders and lists, with its sounds, and they
work with keyboard, mouse and controller. The normal Settings row is not changed.

It writes the same .txt files you would edit by hand. The mods themselves
are not included, and you only need the ones you want: a tab shows only if its
mod is installed.

No game file is modified, and this download contains no game files or assets.

## Requirements

  * GTA VI v1.0.2.1, played on PC with a runner that loads VISE.
  * VISE. Tested in game with VISE 0.9.7, 0.9.8, 1.0.0 and 1.2.1. Other
    versions are not tested.
  * At least one of these mods: More Saved Outfits and Rename, Extended Trunk
    Outfits, Hair Control.
  * Your own copy of the game.

Tested in game on LMB 0.8.1, with keyboard, mouse and controller. On VODKA, only an
earlier version was tested, before the Hair Control tab was added.

## Install

Easy way:

1. Close the game and extract the whole zip anywhere.
2. Double-click Install.cmd. It looks for your LMB and VODKA installs (and other
   VISE runners), shows which ones have VISE, and installs where you choose.
   If yours is not listed, pick [B] and select the folder that contains
   vise_core.dll (VODKA: the vodka.exe folder; LMB: the bin folder).
   The installer is a plain PowerShell script (installer\install.ps1): it only
   copies the file below, nothing else.

By hand:

1. Close the game.
2. Find your VISE folder: the one that contains vise_core.dll and plugins\
   (LMB: the bin folder; VODKA: the vodka.exe folder).
3. Copy the "plugins" folder from this zip into it, so you get:
```
       plugins\extras_menu.asi
```

## Good to know

  * Restart the game to apply a change: the mods read their settings when the game
    starts. The menu says so too.
  * Lowering the number of saved outfits deletes the outfits in the places you
    remove, the next time the game saves. The menu asks first.
  * Before lowering the number of hats, masks and glasses, take the extra ones out
    of the trunk.
  * "Restore Default" puts back the default of the setting. "Restore All" puts
    back the defaults of the tab; the game asks you first.
  * While it listens for a key, Esc cancels, and so does waiting 10 seconds. To
    choose a key or button it keeps for itself (Esc, or B / Circle on the
    controller), use the list, or the .txt file if it is not in the list.
  * With the mouse, click on the name of the row.

## Uninstall

Close the game, run Install.cmd, pick your install and choose [R]emove. Or delete
plugins\extras_menu.asi and plugins\extras_menu.log by hand. Your mods keep the
settings you chose.

## Files and logs

```
  plugins\extras_menu.asi       the plugin (C++, source in src\)
  plugins\extras_menu.log       log, written by the plugin (.log.old: the time before)
  plugins\*.txt.before-extras   your settings file as it was before the first change
```

If something does not work, extras_menu.log says what was found and changed. The
plugin checks the game's code before touching it. If the game is not the version it
expects, or another mod already changed the same place, it adds nothing and says so
in the log.

## How it works

  1. VISE adds the row to the pause menu. When you select it, the game opens its
     Settings screen, and the plugin puts its own tabs in place of the usual ones.
  2. The switches, sliders and lists are made by the game itself. The plugin only
     gives them a number to change and writes that number in the mod's .txt file.
  3. A row is filled this way only when you come from Extras: from the normal
     Settings row, the game does its usual work.

## Known limits

  * Only works with game version 1.0.2.1.
  * The texts are in English, and the screen is still titled "Settings".
  * It only knows the three mods above.
  * Mods that change the same Settings screen, such as Native Settings, cannot work
    together with it. The first one to load wins, and the log says so.
  * The pause menu has room for about 5 rows from all your mods together.

## Building from source

Visual Studio 2022 (x64 tools): run src\build.bat, which produces extras_menu.asi.

## Disclaimer

Fan-made, free, single-player only. Do not use online. Not affiliated with or
endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto and GTA VI
are trademarks of Take-Two Interactive. Use at your own risk.

License: MIT (see LICENSE). VISE SDK files (MIT) and ViceHook (MIT): see
THIRD-PARTY.txt.
