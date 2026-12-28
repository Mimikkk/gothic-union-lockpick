# gothic-union-lockpick

Skyrim-like lock picking for *Gothic I*, *Gothic II: Night of the Raven* and *The Chronicles of Myrtana: Archolos*. A Union plugin: you feel for the right angle instead of remembering "left, left, right".

[![Four locks are picked in Gothic I](docs/demo.webp)](docs/demo.mp4)

Move the pick, then turn the lock. The closer you are, the further it turns. Push too long in the wrong place and the pick breaks.

| | |
|---|---|
| Mouse, or A / D | move the pick |
| W, or the action key | turn the lock |
| S | leave |

![The simple, solid, masterly and legendary lock](docs/looks.jpg)

## Install

Close the game and unpack the package from the [latest release](https://github.com/Mimikkk/gothic-union-lockpick/releases/latest) or [Nexus Mods](https://www.nexusmods.com/gothic2/mods/192) into its folder.

| Game | Package |
|---|---|
| Archolos | `-Gothic2-Archolos.zip` |
| Gothic II: Night of the Raven 2.6 with [Union](https://worldofplayers.ru/threads/40376/) | `-Gothic2-Archolos.zip` |
| Gothic I 1.08k_mod with Union | `-Gothic1.zip` |

To uninstall, delete `System\Autorun\zLockpick.dll`. Saves do not change.

## Settings

`System\Gothic.ini`, section `[LOCKPICK]`, after the first start:

| Entry | Default | |
|---|---|---|
| `Difficulty` | `easy` | or `medium` |
| `Look` | `gothic` | `brass` = the look of the first version |
| `MouseSpeed` | `1.0` | |
| `Enabled` | `1` | `0` = the original locks |

| Width of the right angle | Easy | Medium |
|---|---|---|
| Simple | 36° | 22° |
| Solid | 24° | 14.5° |
| Masterly | 12° | 7° |
| Legendary (one chest in Archolos) | 3° | 2° |

## Good to know

- Skill, thieves' equipment and the spell for locks make the right angle wider. Dexterity protects the pick, as before.
- Locks that need a key still need it. The gate of the quest MG103 keeps its original lock.
- A gamepad was not tested.

## Development

`. tools\common.ps1; Invoke-Build` for Archolos and Gothic II. For Gothic I run CMake with `-DENGINE=G1 -B build-g1` in a Visual Studio prompt for x86.

| Test | |
|---|---|
| `build\rules_test.exe` | the rules, without the game |
| `tools\test.ps1` | a test player opens locks in the real game. Needs [gothic-union-fastsave](https://github.com/Mimikkk/gothic-union-fastsave) next to this folder |
| `tools\test.ps1 -Keys` | with the real mouse and keyboard |
| `tools\test.ps1 -Last` | the last pick breaks |
| `tools\test.ps1 -Lock DAGOBERT_CHEST` | one lock by its name |
