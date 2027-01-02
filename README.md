# Mod Settings for Persona 3 FES

Configure mods inside the game: open **Config** in the camp menu or the main menu and press **R1**. Every installed mod that supports it
is listed there from A to Z, each with its own page. Settings are kept for each playthrough, or once for all of them if the mod wants that.

For [PS2-IRX-ME](https://github.com/Primogenitor33/ps2-irx-me), US version (`SLUS-21621`). Works for `.irx` and `.ram` mods.

## Install

Put `modsettings.irx` into `irxme/p3fes` and add it to `plugins.txt`, above your other mods:

```
modsettings.irx
```

[p3toml](p3toml) is built in, also for mods that use it themselves. You don't need `p3toml.irx` any more: if you have one, remove it and its
line in `plugins.txt`. One that a mod brings along does no harm below `modsettings.irx`, it sees that p3toml is there and doesn't stay.

| Button | |
|---|---|
| R1 | From the game's Config to Mod Settings |
| L1 | Back to the game's Config, from any page |
| Up, Down | Choose. A press at the end goes on at the other end, holding stops there |
| Cross | Open a mod, switch a setting |
| Left, Right | Change a setting |
| Triangle | Back to the default |
| Circle | One page back. From the list of mods it closes Config |

## Add it to your mod

A `.ram` plugin, or an `.irx` with an `ee` folder:

```cpp
#include "p3settings.hpp"

static int speed = 1, loud = 1;
static constexpr const char *speeds[] = { "Slow", "Normal", "Fast" };

P3_SETTINGS("mymod", "My Mod", nullptr, nullptr,
	p3s::choice("speed", "Walking speed", "How fast you walk.", speed, speeds, 1),
	p3s::toggle("loud", "Loud steps", "Everybody hears you.", loud, 1));
```

Then just use the variables. The `1` at the end of each setting is its default, for a choice counted from 0. The four things in front are:

1. the name in the TOML file, which you should never change
2. the title in the game
3. a function to call after a change, or `nullptr`
4. a TOML file of your own with the defaults, or `nullptr`

There is also `p3s::number(key, label, help, variable, default, min, max, step)`.

### Settings that only matter sometimes

Put `p3s::when(variable, value)` in front of settings that only make sense when another one has a certain value. They appear below it, a little
further in, and are gone when it is changed:

```cpp
	p3s::toggle("random", "Randomize tracks", "Plays a random track each time.", randomize, 0),
	p3s::when(randomize, 1),
	p3s::choice("start", "Track start", "Where a track begins.", start, starts, 0),
	p3s::number("fade", "Fade in", "In frames.", fade, 20, 0, 120, 5),
	p3s::always(),
	p3s::number("volume", "Volume", "From 0 to 100.", volume, 80, 0, 100, 10));
```

- It counts for everything after it, up to the next `p3s::when` or `p3s::always()`. `p3s::when(variable, from, to)` takes a range.
- If the setting it depends on isn't shown itself, neither are these.
- This is only about what is shown. Settings that aren't keep their values, and are in the TOML file, so check the first one in your mod, too.
- In an `.irx` without EE code it is `settings.when(0, 1)` and `settings.always()`. The first number says which setting, counted from 0.
- An older `modsettings.irx` doesn't list a mod that uses this, and its settings keep their defaults. Mods that don't use it work with both.

Long titles and names are drawn narrower to fit. About 25 letters fit for a setting, and 14 for the name of a choice.

### The same settings in every playthrough

Use `P3_SETTINGS_GLOBAL` instead of `P3_SETTINGS`, with the same arguments, for things that depend on the player and not on the game they play, such as
the kind of controller. In an `.irx` without EE code it is `publish_global` instead of `publish`.

- It counts for the whole mod, hidden settings too.
- The values are in `irxme/p3fes/modsettings/global.toml`. They are read when the game starts, and a change is written right away, also in the main menu
  and before the first save.
- New Game, loading or linking a save and returning to the title screen don't change them. Your function for changes is still called then.
- If you change a mod from one to the other, its settings begin with the defaults. The old values stay in their files, unused.
- An older `modsettings.irx` doesn't know global mods: they aren't listed there and keep their defaults.

### Hidden settings

`p3s::hidden(key, variable, default)` is kept like the others, but the player doesn't see it: for things your mod wants to
remember, such as a tutorial that was shown. It goes into the same list:

```cpp
	p3s::hidden("tutorial_seen", tutorial_seen, 0));
```

Your mod changes the variable, and the library notices. It is written to the TOML file about half a second after the last change, and before
a save or a return to the title screen. Don't change it in every frame: then it is only written every 600 frames, and so are those of other mods.
It is a whole number, and two more arguments limit what is accepted from the file: `min, max`.

Unless the mod is global:

- A new game begins with the default, and loading a save brings back the value of its playthrough. The function for changes is called after both.
- The value belongs to the playthrough, not to a single save: an older save of the same playthrough gets the newest value.
- Before the first save of a game, it is only kept in memory.

And always:

- Only change hidden settings yourself. A change of your mod to any other setting isn't noticed.
- A mod that has only hidden settings isn't listed in the game.

An `.irx` without EE code uses `p3settings_irx.hpp`, the example is at its top. There, a hidden setting is changed with `set`.

### Other button names

The tabs at the top of Config show L1 and R1. A mod that shows the buttons of another controller can draw its own there:

```cpp
static bool draw(int button, int x, int y, int w, int h)
{
	if (!xbox) return false;               // L1 and R1 as always
	draw_my_picture(button == p3s::BUTTON_L ? LB : RB, x, y);
	return true;
}
P3_BUTTONS(draw)
```

It is called in every frame that shows the tabs, so a change is seen at once. The place is 56 x 18 on the game's screen of 640 x 448. Draw at depth
1, or the tab covers it. This only changes what is shown: the buttons stay L1 and R1. It needs code on the EE, and only one installed mod can do it.

Your mod doesn't depend on this one. Without `modsettings.irx` the variables keep the values you gave them, so give them your defaults.

## How a playthrough is recognized

The game's saves are only read, never written to, and names don't matter.

- **Journey 1, Journey 2, Answer 1 ...** The two parts of the game are counted separately, and so is every memory card.
- Whenever the game has saved, the library notes a fingerprint of that save, made from all of its data, and the playthrough it belongs to.
  It remembers one save for each slot: 16 of The Journey and 16 of The Answer for each card.
- Whenever a save is loaded, its fingerprint tells the playthrough. If you save over a slot, it belongs to
  the playthrough that saved there last, and the save that was there before is forgotten. The other saves of the old one keep their settings.
- **New Game** starts a new playthrough with what you set in the main menu, also if you transfer data from the first Persona 3.
- **New Game+** goes on in the same playthrough, with the same settings.
- A save copied to another card starts with a copy of its settings there, as long as the original is still in its slot. From the next save on, the
  two are independent.

Changes are written right away, not when you save the game. In a new playthrough, or with a save that isn't linked yet, they
are kept in memory until the next save.

In the TOML file a toggle is `true` or `false`, a number is itself, and a choice is its place in the list, counted from 0.

### In the main menu

What you set there is for the next game you start: it begins with those settings, and they are written with its first save.

- Loading a save with settings of its own uses those instead. A save that isn't linked yet keeps what you set in the main menu.
- Leaving the list of saves, or choosing the other part of the game, changes nothing.
- When you come back to the title screen from a game, everything is at its defaults again. What you set in a new game and never saved is gone.

### Save Slots

In the camp menu, the last entry on the page lists the 16 slots of the part you are playing, and the playthrough of each. A save is **not linked** if it
was made before you installed this, or while the mod wasn't loaded. Choose it, then the playthrough it belongs to, and it uses those
settings from then on. On a new card, save the game once first: until then there is no playthrough to choose. If you save without
linking it first, it becomes a playthrough of its own.

Only playthroughs that still have a slot are offered. If you link the last save of one to another by mistake, you can still take it back until you
close the game. Its TOML file is never deleted. A save that you restore from a backup has to be linked again if its slot was saved over since.

### What is on the memory card

After the first save, the library makes one folder of its own on the card in slot 1. The console's Browser shows it as **Persona 3 FES Mod
Data**, 19 KB. It holds an ID that tells this card from others, and its icon. It is written once, after the game is done with
its save, and can't be copied in the Browser.

The folder needs 24 KB of free space. With less, nothing is written to the card: the game saves as always, but the save can't be linked to its
settings. Free some space and save again.

If you delete the folder or format the card, the next save makes a new ID and the card counts as a new one: a save that is still known starts
with a copy of its settings. A copy of a whole card image has the same ID, so both share their settings.

| File in `irxme/p3fes/modsettings` | |
|---|---|
| `8995B785/journey1.toml`, `answer1.toml` ... | The settings of each playthrough, in a folder for each card |
| `global.toml` | The settings of mods that have the same in every playthrough |
| `saves0.bin`, `saves1.bin` | Which slot belongs to which playthrough, for 64 full cards. Then the oldest links make room. Written in turn, so one is always whole |

If you delete the `.bin` files, the TOML files stay, but your saves are no longer linked to them.

PCSX2 save states bypass all this: the game doesn't load a save then. The settings are those that were in memory in the state.

## Tested

In PCSX2, with copies of memory cards: both parts of the game, the first save of a New Game, linking saves, saving over a slot, New Game+, a
save copied to another card, swapping and removing cards while the game runs (also in the middle of linking), full and nearly full cards,
folder memory cards, settings from the main menu in a New Game and with linked and unlinked saves, a full list of links, hidden settings
of a `.ram` and an `.irx` mod, global settings of both, settings that depend on others in both, button names drawn by another mod, and the folder in
the console's Browser. Transferring data from the first Persona 3 was tried with a renamed FES save, up to the choice of difficulty.

Not tested: a real PS2, and many mods at once.

## Build

With the toolchain of PS2-IRX-ME, in its folder. It has to be newer than 1.1.0, so that the menu goes where there is room. The
`irxme.irx` in the game can be an older one:

```bash
./irxme plugin PATH/modsettings --game p3fes
./irxme plugin PATH/example --game p3fes
```

## Credits

- Mod Settings: Primogenitor33
- [p3toml](p3toml), which reads and saves the TOML files: alexankitty. It is built into `modsettings.irx` unchanged, and any plugin can use it, see its own README.

## License

[GPL-3.0](LICENSE)
