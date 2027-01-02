# gothic-union-lockpick

Lock picking as a small game for *Gothic I*, *Gothic II: Night of the Raven* and *The Chronicles of Myrtana: Archolos*. A Union plugin with four ways to pick a lock, instead of remembering "left, left, right".

[![Four locks are picked in Gothic I](docs/demo.webp)](docs/demo.mp4)

| Way | |
|---|---|
| Feel (default) | Find the one right angle and turn the lock. The closer you are, the further it turns |
| Rings | The same for one ring after another, from the outside in. A broken pick lets one ring go |
| Tumblers | Kick a tumbler up and push again while it is at the top, to hold it there. A push at the wrong moment also drops the last one that was held |
| Plates | The works of the lock stand in front of you: plates with seven holes. Slide each one until its pin is in the middle hole and jumps up. Some plates pull others along, and you have to find out which. When all are in line, the bolt falls |
| Combination | Left and right, as in Gothic itself |

Every push in a wrong place wears the pick, until it breaks. Move it slowly and you hear a click near the right place. False clicks are quieter. With Plates, only pushing against the end of a plate wears it.

| | |
|---|---|
| Mouse, or A / D | move the pick, or choose a tumbler |
| W, or the action key | turn the lock, or kick the tumbler |
| S | leave |

With Plates, W and S or the mouse choose a plate, A and D push it by one hole. Holding the action key puts all of them back, which costs nothing. S at the plate in front leaves.

![The simple, solid, masterly and legendary lock](docs/looks.jpg)

## Install

Close the game and unpack the package from the [latest release](https://github.com/Mimikkk/gothic-union-lockpick/releases/latest) or [Nexus Mods](https://www.nexusmods.com/gothic2/mods/192) into its folder.

| Game | Package |
|---|---|
| Archolos | `-Gothic2-Archolos.zip` |
| Gothic II: Night of the Raven 2.6 with [Union](https://worldofplayers.ru/threads/40376/) | `-Gothic2-Archolos.zip` |
| Gothic I 1.08k_mod with Union | `-Gothic1.zip` |

To uninstall, delete `zLockpick.dll` and `zLockpick.d` in `System\Autorun`, and `zMimikkk.d` if no other plugin of mine is there. Saves do not change.

## Settings

In the game: "Union & Plugins" > "Mimikkk plugins" > "Lockpick". Changes count from the next lock on. They are saved in `System\Gothic.ini`, section `[LOCKPICK]`:

| Entry | Default | |
|---|---|---|
| `Mode` | `0` | `0` Feel, `1` Rings, `2` Tumblers, `3` Plates, `4` Combination |
| `Level` | `1` | `0` easy, `1` medium, `2` hard |
| `Mouse` | `2` | speed of the mouse: `0` to `4` = 50, 75, 100, 150, 200 % |
| `Flat` | `0` | `1` = the flat pictures of version 1.3, only for Feel |
| `Look` | `gothic` | `brass` = the look of the first version, only for Feel |
| `MouseSpeed` | `1.0` | a finer number for the mouse |

`Difficulty` and `Enabled` of version 1.3 are no longer used. An `Enabled=0` from before becomes Combination at the first start.

The length of the combination decides how hard a lock is. On medium:

| Lock | Moves | Feel | Rings | Tumblers | Plates |
|---|---|---|---|---|---|
| Simple | up to 4 | 12° | 1 ring, 12° | 2, 0.12 s | 4, 8 pushes |
| Solid | 5 or 6 | 9° | 2 rings, 10° | 3, 0.11 s | 5, 11 pushes |
| Masterly | 7 to 14 | 5° | 3 rings, 8° | 4, 0.09 s | 6, 14 pushes |
| Legendary | 15 and more | 3° | 5 rings, 6° | 5, 0.07 s | 7, 17 pushes |

A new pick breaks after 2 mistakes, or 3 with several rings. Easy makes the right place 1.3 times as wide and forgives one mistake more, hard makes it 0.75 times as wide. Plates have more or fewer links and pushes instead.

## Good to know

- Skill and dexterity make a pick bear more mistakes. They do not make the lock easier.
- Thieves' equipment and the spell for locks take a ring, a tumbler or a plate away.
- On hard with Feel, the right place moves when a pick breaks.
- The plates of a chest are always linked in the same way. When a pick breaks, they jump back for a beginner, and on hard for everybody. A master has one link less.
- With Rings, a master thief sees to which side the next ring wants to go.
- Locks that need a key still need it. The gate of the quest MG103 keeps its original lock.
- A gamepad was not tested.

## Development

Needs Visual Studio 2022 with *Desktop development with C++*, and [Rust](https://rustup.rs).

```
git clone --recurse-submodules https://github.com/Mimikkk/gothic-union-lockpick.git
cd gothic-union-lockpick
cargo xtask build
cargo xtask install archolos     or g2, g1, or the folder of a game
```

| Test | |
|---|---|
| `cargo xtask check` | the rules, without the game, and how many picks simulated players lose |
| `cargo xtask play tests/play/locks.toml` | a test player opens locks in a copy of the game. `ZLOCKPICK_TEST` in that file can also be `keys` (real mouse and keyboard), `last` (the last pick breaks) or `lock=DAGOBERT_CHEST` |
| `build\preview.exe art\km FOLDER` | pictures of all locks, without the game. Build it with `cmake --build build --target preview` |
| `build\paint.exe art FOLDER` | paints the pictures of the locks with tumblers and plates again. Target `paint` |
| `cargo xtask texture` | paints all other pictures again |
| `cargo xtask menu` | makes the menu from `menu/menu.toml` |

The same commands for all my plugins: [gothic-union-root](https://github.com/Mimikkk/gothic-union-root).

## License

[MIT with one added condition](LICENSE): Anthropic may not train models on it. Parts made by others keep their own licenses.
