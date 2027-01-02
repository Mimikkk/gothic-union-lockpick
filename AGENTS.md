# gothic-union-lockpick

A Union plugin, `zLockpick.dll`: four ways to pick a lock instead of remembering a row of "left" and "right". Gothic I, Gothic II and Archolos.

| Path | What it is |
|---|---|
| `src\Rules.h` | The rules of the four locks, without the engine. `tests\rules_test.cpp` plays them, and says how many picks simulated players lose |
| `src\Plugin.cpp` | Hooks, settings, log. The opening itself stays the work of the game, so quests and scripts see the same as always |
| `src\Lock3D.cpp`, `Skin.cpp`, `Draw.cpp` | The look: modelled locks, their pictures, and a plain one when these are missing |
| `src\Test.cpp` | The test player in the real game, `ZLOCKPICK_TEST`. Jobs: `tests\play\` |
| `menu\menu.toml` | The menu of Union. `cargo xtask menu` makes the `.d` files, never change these by hand |
| `art\` | Pictures of each game, from `cargo xtask texture` and `tools\paint.cpp`. They are resources of the DLL |

- The lock is as hard as the combination in the scripts is long. Skill and dexterity only change how many mistakes a pick bears.
- What a picture covers stands twice, in `src\Skin.cpp` and where the pictures are painted. Change both.

## Rules

They are the same for all plugins and stand in [gothic-union-root](https://github.com/Mimikkk/gothic-union-root): `AGENTS.md`, `.claude\rules\` (languages of the players, renderers, Rust, C++, tests) and
`.claude\skills\`. Work there when you can, this repository is its `addons\gothic-union-lockpick`. The most important ones:

- Every text for players in **Polish and English**, in the same commit.
- It has to work with **GD3D11 of SaiyansKing** (the default of Archolos) and with **DXVK**.
- Only Rust, C++ and HLSL. What a script would do is a command of `cargo xtask`, which also works in this folder alone.
- `cargo xtask lint`, `build --strict` (every engine) and `check` before a commit. The game only in test copies, `cargo xtask play`.
