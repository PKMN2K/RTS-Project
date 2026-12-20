# Breakwater

Breakwater is a single-player 3D skirmish on one island. Take the center relay, build up a squad, and destroy the red core before its defenders overrun your base. The match begins on your first order. A win or loss opens the replay menu.

![Two blue Kestrels engage an enemy aircraft above a defended base](skirmish.jpg)

## Play

Extract the complete package and launch `Breakwater.exe` on Windows x64 or `./Breakwater` on Linux x64. Keep the PCK, native library and `models/` folder next to the executable. The vehicles and core use original M3 models and DDS maps. Terrain, effects and sounds are generated locally. Neither development nor play requires installed games or retail data.

1. Right-click the gold relay. Your four tanks and one Kestrel start selected. Keeping tanks there for four uncontested seconds raises income from 4 to 10 alloy per second.
2. Press **Q** for a Skiff, **W** for a Kestrel or **E** for a tougher, longer-range Breaker. Reinforcements defend the base until ordered forward. Backspace cancels and refunds the last order in the queue.
3. Press F to include reinforcements, then right-click the ground near the red core to engage along the way. Right-click an enemy directly to focus fire. The first counterattack starts at 30 seconds, then waves deploy every 24 seconds.

Use left-click or a selection box to pick units. Shift toggles a clicked unit or adds a selection box. A and M arm attack-move and move commands. H orders units to hold. Zoom with the wheel, pan with the middle button or arrows, and reset with Home. The minimap accepts camera jumps and right-click orders. F1 opens the guide. See [all controls](../../../games/breakwater/PLAY.txt).

## Command aircraft

Each side starts with one Kestrel. Press **3** to select all friendly aircraft or click a ship above its shadow. Right-click to advance and engage enemies. Right-click an enemy to focus fire. A mixed selection sends the attack order to units that can hit the target. Press **M** and click to make a direct flight without engaging along the way. The aircraft hover and defend on arrival. **H** stops them immediately.

| Unit | Select | Train | Alloy | Build time | Targets | Can capture |
| --- | --- | --- | ---: | ---: | --- | --- |
| Skiff | 1 | Q | 60 | 3 s | Ground and air | Yes |
| Breaker | 2 | E | 110 | 5.5 s | Ground | Yes |
| Kestrel | 3 | W | 95 | 4.5 s | Ground and air | No |

Use Kestrels to cross ridges, chase retreating tanks or protect a landing zone. Enemy Skiffs and the core can fire back. Aircraft do not contest relay control, so keep at least one tank on the pad during a capture. The dashed line shows the position below each selected aircraft. Triangles on the minimap show flight direction.

## Customize models

Open **Models** or press **F2** to customize the Kestrel, inspect clips and team colors, or drop a custom MD34 model into the match. See the [Model Bay guide and format coverage](models.md).

## Build from source

Run the commands from the repository root with GNU Make, a C11 compiler with GNU extensions, and the **Godot 4.8 stable** executable on PATH as `godot`. Set `GODOT=/absolute/path/to/godot` on the make command if needed. The build uses Godot's generated C extension interface. No godot-cpp, SDL, archive tools, script VM or retail installation is needed for this target.

On Linux x64, build, import and launch with one command.

```sh
make -f games/breakwater/Makefile play
```

For Windows x64, use a MinGW-w64 shell with GNU Make. Set `WINCC=gcc` if the compiler is named `gcc`. Build the library before opening the project. You can also cross-compile the Windows library from Linux with `WINCC=x86_64-w64-mingw32-gcc`.

```sh
make -f games/breakwater/Makefile windows WINCC=gcc
godot --headless --path games/breakwater/godot --import
godot --path games/breakwater/godot
```

For the editor, import [project.godot](../../../games/breakwater/godot/project.godot) after building your platform library. Close the running game and editor before replacing a loaded library. If `BreakwaterSim` is unknown, check that `godot/bin/breakwater.so` or `godot/bin/breakwater.dll` exists under the game folder, confirm the 4.8 version, and run the import command again. Delete `build/breakwater/gdextension_interface.h` before changing engine versions to regenerate it.

On a clean Linux checkout the 4.8 headless editor could abort at shutdown when discovering the native extension during the first import. The platform build writes the standard `.godot/extension_list.cfg` if missing so the extension loads at startup. Subsequent scans are left to the editor. If you remove the cache, rerun the platform build before the import.

## Test and export

```sh
# Native simulation on Linux without the editor
make -f games/breakwater/Makefile test
# Native match, Godot match and viewport controls on Linux
make -f games/breakwater/Makefile check
# Existing engine integration tests with the full OpenRealm build dependencies
make test-sc2 test-sc2-engine opensc2
make test
```

The standalone tests verify ownership, target filters, flight over obstacles and ground units, formation spacing at map edges, hold and move, spending, refunds, ground capture, both win conditions and restart. The Godot tests require the `BREAKWATER PASS` markers in `build/breakwater/*.log`. The controls test routes input through the viewport and checks that rendered and simulated positions agree at 10 FPS.

Install the matching Godot export templates and compile each target's library. On a Linux export host with MinGW-w64, use the following commands.

```sh
make -f games/breakwater/Makefile export-linux export-windows
build/breakwater/linux/Breakwater --headless -- --smoke
```

Package each executable with its PCK, native library and the complete loose `models/` directory copied by the Makefile. Include [PLAY.txt](../../../games/breakwater/PLAY.txt), the [OpenRealm license](../../../LICENSE), the [Barlow license](../../../games/breakwater/godot/fonts/OFL.txt) and Godot's [license](https://github.com/godotengine/godot/blob/4.8-stable/LICENSE.txt) and [third-party notices](https://github.com/godotengine/godot/blob/4.8-stable/COPYRIGHT.txt). On Windows the same `--headless -- --smoke` arguments run the bounded match. Success exits with code 0 and prints the pass marker where a console is available.

## Code map and customization

| To change | Start in |
| --- | --- |
| Starting alloy, relay income, radius, capture time, wave timing and population limit | [game/rules.h](../../../games/breakwater/game/rules.h) |
| Vehicle statistics, formation spacing, reinforcement logic, AI and objectives | [game/battle.c](../../../games/breakwater/game/battle.c) |
| Coast and solid rock positions, map conversion and collision grid | [game/island.c](../../../games/breakwater/game/island.c) |
| Mouse and keyboard bindings, simulation clock, camera, selection | [godot/match.gd](../../../games/breakwater/godot/match.gd) |
| M3 unit assets, DDS materials and animation | [Model Bay guide](models.md) and [original models](../../../games/breakwater/models) |
| Unit presentation and terrain | [armor.gd](../../../games/breakwater/godot/armor.gd), [island.gd](../../../games/breakwater/godot/island.gd) and [facets.gd](../../../games/breakwater/godot/facets.gd) |
| HUD, portraits, feedback, audio | [panel.gd](../../../games/breakwater/godot/panel.gd) and [sound.gd](../../../games/breakwater/godot/sound.gd) |

Rebuild the native library after tuning rules. The initial map response supplies the HUD's unit costs, training times, cap, relay radius, capture duration, income and wave timings. Adjust the scenario tests when changing the starting balance.

### How OpenRealm runs a match

- The native host creates one in-process match and an OpenRealm game export table. It supplies an original, in-memory catalog, fixed island geometry, clock, local player and bot. Each simulation step advances 100 ms. The stock game client and external map loaders are outside this path.
- The host reuses the engine's existing C game module under `games/starcraft-2/game/`. Both targets include `g_unit.h` and the shared `g_motion.h` scheduler. `skills/s_orders.c` handles move, attack, target and hold. `skills/s_attack.c` resolves weapons and damage. `server/sv_world.c` supplies spatial queries. The island translation unit includes `server/sv_routing.c` with this target's map callbacks. Identifiers inherited from engine modules refer to source code in this repository. The C simulation loads no game archive, external executable or graphics data. Godot reads the original loose models and textures.
- Kestrels use OpenRealm's flying movement with a clearance of 3.45 world units. Their ground collision footprint is zero. The host separates aircraft from one another after each step, gives air and ground units independent slots in mixed formations, and omits aircraft from relay checks. The optional `excluded_targets` mask in `g_sc2_local.h` lets `s_orders.c` apply the same exclusions to direct attacks and automatic acquisition. It defaults to zero. Breakers exclude the air flag.
- Godot sends commands through the GDExtension in `game/bridge.c`. It renders the returned state, interpolating between the last two native positions. Starting interpolation at the last displayed position instead can freeze movement at exactly one tick per frame. The C host owns damage, movement, economy and victory. Neither the upstream network protocol nor its save format changes.

### Local interface

`BreakwaterSim.dispatch(operation, selection, target, x, z)` accepts five integers and returns JSON. Operations in [battle.h](../../../games/breakwater/game/battle.h) and `match.gd` must stay in sync. Ground coordinates are hundredths of a world unit. Slot 0 is the local client, slots 1 and 2 are cores, and slots 3 through 30 are mobile units. Bit `1 << slot` selects a vehicle. The host rejects friendly attack targets and filters selection by ownership. Increasing the cap above 14 per side requires a wider mask and a larger slot pool.

`RESET` initializes state. `MAP` returns shore points, rock circles and rules. `TRAIN` uses target 1 for a Skiff, 2 for a Breaker or 3 for a Kestrel. Result 5 means no selected weapon can hit the target. `MOVE` and `ADVANCE` use coordinates, `TARGET` uses an enemy slot, `HOLD` uses the mask and `CANCEL` removes the last queued item. Only `STEP` advances time. A snapshot unit row contains slot, spawn serial, team, kind, x, z, angle in milliradians, health, maximum health, moving flag, last victim slot and altitude in hundredths of a world unit. Altitude is appended at index 11. A new serial means the slot was reused. Zero health removes the visual unit. Victim 0 means no shot this tick. Team 0 is neutral, 1 blue and 2 red. `winner` stays 0 while playing.

The prototype supports one local player and a wave opponent. It has one island, two ground classes, one aircraft class and one capture point. There is no multiplayer, save system, campaign, construction mode or map editor in this target.
