# gothic-union-lockpick

A Union plugin for *The Chronicles of Myrtana: Archolos*, *Gothic II: Night of the Raven* and *Gothic I*. You pick a lock by feeling for the right angle, as in Skyrim, instead of remembering "left, left, right".

[![Four locks are picked in Gothic I](docs/demo.webp)](docs/demo.mp4)

Move the pick and try to turn the lock. The closer you are to the right angle, the further it turns. If it is stuck and you keep pushing, the pick turns red and breaks.

| | |
|---|---|
| Mouse, or A / D | move the pick |
| W, or the action key | turn the lock |
| S | leave |

Harder locks look different. The simple, solid, masterly and legendary one:

![The four locks](docs/looks.jpg)

## Install

Close the game and unpack the package from the [latest release](https://github.com/Mimikkk/gothic-union-lockpick/releases/latest) into its folder. The file ends up at `System\Autorun\zLockpick.dll`. Delete it to uninstall. Saves do not change.

| Game | Package | |
|---|---|---|
| Archolos | `-Gothic2-Archolos.zip` | Union is already part of the game |
| Gothic II: Night of the Raven 2.6 | `-Gothic2-Archolos.zip` | needs [Union](https://worldofplayers.ru/threads/40376/) |
| Gothic I 1.08k_mod | `-Gothic1.zip` | needs Union |

Also on [Nexus Mods](https://www.nexusmods.com/gothic2/mods/192).

## Settings

`System\Gothic.ini`, section `[LOCKPICK]`, after the first start:

| Entry | Default | |
|---|---|---|
| `Difficulty` | `easy` | or `medium` |
| `Look` | `gothic` | `brass` = the plain look of the first version |
| `MouseSpeed` | `1.0` | |
| `Enabled` | `1` | `0` = the original locks |

| Width of the right angle | Easy | Medium |
|---|---|---|
| Simple | 36° | 22° |
| Solid | 24° | 14.5° |
| Masterly | 12° | 7° |
| Legendary (one chest in Archolos) | 3° | 2° |

## What did not change

- Who may try, and which locks only open with a key.
- Skill, thieves' equipment and the spell for locks still help. They used to make the combination shorter, now they make the right angle wider.
- Dexterity protects the pick. If you could not break a pick before, you cannot now.
- The gate of the quest MG103, which only a spell can open, keeps its original lock.

A gamepad was not tested.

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
