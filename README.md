# gothic-union-lockpick

Also on [Nexus Mods](https://www.nexusmods.com/gothic2/mods/192).

Union plugin for *The Chronicles of Myrtana: Archolos*, *Gothic II: Night of the Raven* and *Gothic I*: locks are picked by feeling for the right angle, like in Skyrim, instead of
remembering a row of "left" and "right".

[![Picking the lock of a chest: a pick breaks, then the lock opens](docs/demo.webp)](docs/demo.mp4)

Click for the video with sound. It shows the brass look of the first version. Now there are four locks, painted after the doors and
chests of the games. The harder a lock is, the richer it looks:

![The simple, the solid, the masterly and the legendary lock in Gothic I](docs/looks.jpg)

**Move the pick, then try to turn the lock.** The closer the pick is to the right place, the further the lock turns. In the right
place it opens. If the lock is stuck and you keep pushing, the pick wears out, turns red and breaks.

| | |
|---|---|
| Mouse, or A / D (Q / E, arrow keys) | move the pick |
| W, or the action key | turn the lock |
| S | leave |

## Install

| Game | File |
|---|---|
| *The Chronicles of Myrtana: Archolos*, *Gothic II: Night of the Raven* (2.6) | `zLockpick-<version>-Gothic2-Archolos.zip` |
| *Gothic I* (1.08k_mod) | `zLockpick-<version>-Gothic1.zip` |

Download the package for your game from the [latest release](https://github.com/Mimikkk/gothic-union-lockpick/releases/latest), close the game and unpack it into the
folder of the game. The file ends up at `System\Autorun\zLockpick.dll`. Archolos already
has [Union](https://worldofplayers.ru/threads/40376/), which loads the plugin; Gothic I and II need it installed first. A file for the
wrong engine does nothing.

To uninstall, delete the file.
Saves do not change, and it can be added or removed at any time.

## Settings

`System\Gothic.ini`, section `[LOCKPICK]`. The entries appear after the first start.

| Entry | Default | |
|---|---|---|
| `Difficulty` | `easy` | `easy` (łatwa) or `medium` (średnia) |
| `Look` | `gothic` | `gothic` = four locks of iron, from simple to legendary, `brass` = the look of the first version |
| `MouseSpeed` | `1.0` | how far the mouse moves the pick |
| `Enabled` | `1` | `0` = the original locks |

| | Easy | Medium |
|---|---|---|
| Width of the right place: simple lock (3 moves in the original game) | 36° | 22° |
| solid lock (5 moves) | 24° | 14.5° |
| masterly lock (7 moves) | 12° | 7° |
| legendary lock (15 moves or more: one chest with 65) | 3° | 2° |
| Pushing until a pick breaks | 2.6 - 5.2 s | 1.5 - 3 s |
| the same, legendary lock | 1.3 - 2.6 s | 0.8 - 1.6 s |
| Picks per lock for a careful player (simulation) | 1.0 - 1.1 | 1.2 - 1.8 |
| the same, legendary lock | 2.6 | 3.5 |

The screen names the lock itself: simple, solid, masterly or legendary. With more skill the right place gets wider, but the lock keeps its name.

## What stays as it was

- The gate of the quest MG103, which only a spell can open, keeps its original lock.
- Who may try: the talent, the picks, and locks that only a key opens.
- Skill, bonuses for thieves and the spell that opens a part of a lock made the combination shorter. Now they make the right place wider.
- Dexterity and the thief's ring and set protect the pick. Whoever could not break a pick before does not break one now.
- The opening itself is done by the original code, with its sounds, messages and scripts. A broken pick can be heard, as before.

## Development

`tools\common.ps1` has the paths. Build: `. tools\common.ps1; Invoke-Build` for Archolos and Gothic II. For Gothic I run CMake with `-DENGINE=G1` and a folder of its own
(`-B build-g1`), in a Visual Studio prompt for x86. The pictures of the locks are painted by `art/lock.py`.

| Test | |
|---|---|
| `build\rules_test.exe` | The rules without the game (`src/Rules.h`), and a simulated careful player |
| `tools\test.ps1` | A test player in the real game breaks a pick and opens chests and doors. Needs [gothic-union-fastsave](https://github.com/Mimikkk/gothic-union-fastsave) next to this folder |
| `tools\test.ps1 -Keys` | The same with the real mouse and keyboard, also leaving with S |
| `tools\test.ps1 -Last` | The last pick breaks |
| `tools\test.ps1 -Lock DAGOBERT_CHEST` | One lock by its name |

`System\zLockpick.log` lists every lock that was tried.

Tested with all three games in a borderless window at 1920 x 1080, on one PC: a test player opened 4 locks with
version 1.3 in Gothic I, 2 in Gothic II and 3 in Archolos (more with the versions before). A gamepad was not tested.
