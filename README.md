# Ashen Veil

A 2D metroidvania in C++20 and SDL3. You are a Wick, a small burning person made to carry the last flame of Orrhen
through a kingdom that refused to end.

14 regions, 137 connected rooms, 60 enemies, 14 elder beasts, 29 bosses, 12 weapons, 14 abilities, 5 rites, 28 sigils,
26 quests, 31 people and two endings.

## Install

[Click here to install Ashen Veil](https://github.com/Andepzai161211/AshenVeil/releases/latest/download/AshenVeilSetup.exe).
After the installer downloads, run it to install the game and add **Ashen Veil** to the Start menu, where it can be
found with Windows search. The installer is per-user and does not need administrator access.

To build the Windows installer yourself, install [Inno Setup 6](https://jrsoftware.org/isinfo.php) and run:

```powershell
.\build.ps1 -Target AshenVeil -Installer
```

This creates `build\installer\AshenVeilSetup.exe`. To run the unpackaged build instead, use `dist\AshenVeil.exe`;
keep the `assets` folder and DLLs beside it.

## How to play

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Move, look, aim | A D W S or arrows | Stick or D-pad |
| Jump (hold for height) | Space | A |
| Sprint | Left Shift | LT |
| Light attack (hold to charge) | Left mouse | X |
| Heavy attack | Right mouse | Y |
| Dash (hold for a charged dash) | Q | RT |
| Interact | E | B |
| Rite / next rite | R / X | RB / L3 |
| Kindle: hold to heal | F | LB |
| Grapple | C | R3 |
| Weapons | 1 2 3 4 | set in Settings |
| Map / Pause | Tab / Esc | Back / Start |
| Fullscreen | F11 or Alt+Enter | |

Everything except fullscreen can be rebound in **Settings > Controls**.

- Look up or down while attacking to strike in that direction. A downward strike in the air bounces off enemies, spikes
  and shots.
- Dashes cancel most attacks. Attacking out of a dash gives a dash attack.
- Hitting things fills the ember bar. Ember pays for healing and rites.
- Hearths heal you, save, let you travel to other hearths, and bring ordinary enemies back.
- When you die your Ashmarks wait where you last stood safely.

Saves and settings are in `%APPDATA%\AshenVeil`. There are four slots. Each keeps a backup that is used automatically
if the main file is damaged.

## Build

Needs Windows 10 or 11 and Visual Studio with the *Desktop development with C++* workload. SDL3, SDL3_image, SDL3_mixer
and SDL3_ttf are included in `third_party`.

```powershell
.\build.ps1 -Target AshenVeil          # build\bin\AshenVeil.exe, uses .\assets directly
.\build.ps1 -Target AshenVeil -Dist    # also writes a folder to ship: dist\
.\build.ps1 -Target AshenVeil -Installer # builds dist\ and packages build\installer\AshenVeilSetup.exe
.\build.ps1 -Target all -Config Debug
```

Or open the folder in Visual Studio, which reads `CMakeLists.txt`. The message "'vswhere.exe' is not recognized" is
harmless.

## Layout

| Path | Contents |
| --- | --- |
| `src/core`, `src/physics` | Maths, JSON, tile collision and the player's movement controller. No SDL. |
| `src/engine` | Batched renderer with lighting, input and rebinding, audio |
| `src/world`, `src/effects` | Rooms, drawing of rooms, camera, particles |
| `src/entities`, `src/combat` | Player, creatures, the shared attack library, projectiles and danger zones |
| `src/game` | Content loading, saves, the running session, the main loop |
| `src/ui` | HUD, menus, map, conversations, shops, endings |
| `src/debug` | Console, overlays, scripted input, automated tests |
| `tools/worldgen` | Builds the rooms and proves the world can be finished |
| `tools/assetgen` | Paints every sprite and synthesises every sound |

### Changing the game without recompiling

The game reads everything in `assets/data`, `assets/maps` and `assets/animations` when it starts.

- `movement.json`: jump height, speeds, buffers, coyote time, dash timing.
- `weapons.json`: each weapon's moves, with startup, active and recovery times, reach, arc and damage.
- `enemies.json`, `bosses.json`: health, movement style, attack lists, boss phases and arena platforms.
- `npcs.json`, `quests.json`, `progress.json`, `lore.json`: people, quests, shops, items and text.
- `maps/*.json`: one file per room. `tiles` is a text grid; `objects` holds enemies, items, gates and people.

Tile letters: `#` solid, `=` one-way, `/ \` slopes, `^ v < >` spikes, `~` water, `L` lava, `i` ice, `x` crumbling,
`b B S` breakable (any attack, charged dash, slam), `V` veil, `c` climbable, `u` updraft, `h` heat, `R Q` conveyors.

How the rooms were made: the world map, the connections, the gates and the order of abilities were designed by hand in
`tools/worldgen`. The inside of each room is built from templates with a fixed seed, then checked by moving the real
player controller through it. Running `worldgen` again overwrites `assets/maps`, including your edits.

## Developer mode

Start with `--dev`. Nothing below exists in a normal launch.

| Key | |
| --- | --- |
| F1 / F2 / F3 / F4 | State and AI info / hitboxes / collision / frame rate |
| F5 / F6 / F7 | Invincible / freeze AI / fly |
| F8 / F9 / F10 | Unlock everything / reveal the map / defeat what is here |
| ` | Console: `tp <room>`, `boss <id>`, `spawn <id>`, `give ability:dash`, `weapon <id>`... Tab completes, `help` lists |

### Tests

`AshenVeil.exe --test <name> --log out.txt --save-dir some\folder` runs without a window. The exit code is 0 when
everything passes. Add `:1/4` to `rooms`, `enemies`, `bosses`, `moves` or `objects` to run one part of four.

| Name | Checks |
| --- | --- |
| `rooms` | Every door of every room, in and back out |
| `objects` | Every item, lever, gate, brazier, hearth, lorestone and person, used in place |
| `enemies`, `bosses`, `moves` | A bot fights each creature; every attack in every phase is used |
| `weapons`, `player` | Every attack of every weapon, rites, sigils; movement timing, damage, death and return |
| `content` | Every reference between data files; every quest, ability, weapon and sigil can be obtained |
| `saves` | Round trip, damaged and repaired files, bindings, settings |
| `fuzz:N/1` | 40 seconds of random input, including menus, with seed N |
| `perf` | Frame time across the map |

`worldgen` itself checks that the game can be completed from start to finish in the intended order.

## Credits

Code, world, drawings, music and words were made for this game. Typefaces: Cinzel (Natanael Gama) and Crimson Text
(Sebastian Kosch), SIL Open Font License, in `assets/fonts`. Built with SDL3 (zlib licence).
