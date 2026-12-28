# Breakwater

Breakwater is a single-player 3D skirmish with a World Editor, an [Object Editor](objects.md), a [Weapons and Abilities Editor](weapons.md), a [Model and Texture Manager](manager.md) and a [Visual Trigger Editor](triggers.md). Take the relay, build up a squad, and destroy the red core before its defenders overrun your base. The stock match begins on your first order. Missions with enabled triggers begin immediately. A win or loss opens the replay menu.

![Two blue Kestrels engage an enemy aircraft above a defended base](skirmish.jpg)

## Play

Extract the complete package and launch `Breakwater.exe` on Windows x64 or `./Breakwater` on Linux x64. Keep the PCK, native library and `models/` folder next to the executable. The vehicles and core use original M3 models and DDS maps. Terrain, effects and sounds are generated locally. Neither development nor play requires installed games or retail data.

1. Right-click the gold relay. Your four tanks and one Kestrel start selected. Keeping tanks there for four uncontested seconds raises income from 4 to 10 alloy per second.
2. Press **Q** for a Skiff, **W** for a Kestrel or **E** for a tougher, longer-range Breaker. Reinforcements defend the base until ordered forward. Backspace cancels and refunds the last order in the queue.
3. Press F to include reinforcements, then right-click the ground near the red core to engage along the way. Right-click an enemy directly to focus fire. The first counterattack starts at 30 seconds, then waves deploy every 24 seconds.

Use left-click or a selection box to pick units. Shift toggles a clicked unit or adds a selection box. A and M arm attack-move and move commands. H orders units to hold. Zoom with the wheel, pan with the middle button or arrows, and reset with Home. The minimap accepts camera jumps and right-click orders. F1 opens the guide. See [all controls](../../../games/breakwater/PLAY.txt).

## Visual Trigger Editor

Open **F8** to create objectives, time reinforcements and set mission outcomes. Run **Trigger-Editor.cmd** or **./Trigger-Editor.sh** for First Light. Press **F5** to play the example, then **F8** to see the last test. [Build a mission](triggers.md) or [watch the walkthrough](triggers.mp4).

![First Light with the relay capture and support squad](mission.jpg)

## Model and Texture Manager

Press **F7** to edit a type's art on this map. Select a texture to inspect its UVs or replace its DDS. Assign clips for idle, movement, attacks or individual abilities. [Try the Copperwing example and learn how to share models](manager.md). **F2** continues to control the local profile.

![The Kestrel preview and texture bindings](model-manager.jpg)

## Weapons and Abilities Editor

**F6** opens the combat editor. Select a unit or building, assign a weapon, and fill up to three ability slots. **F4** switches to its model and statistics. **F5** starts a playtest. Select a caster and use **Z**, **X** or **C**. Esc cancels targeting.

Try **Weapons-Editor.cmd** or **./Weapons-Editor.sh** to start with [Stormwatch](weapons.md#try-stormwatch). [Tune a projectile, change a power and try the result](weapons.md).

![Halcyon using a shield and lightning in Stormwatch](powers.jpg)

## Object Editor

Run **Object-Editor.cmd** on Windows or **./Object-Editor.sh** on Linux to try the Sunwing fighter and Aegis Mast. **F4** opens the Object Editor on the current draft. [Create a type, change its weapon and share it](objects.md). **F5** starts your playtest. **Tab** switches between production pages.

![The Sunwing fighter in the unit inspector](objects.jpg)

## World Editor

![Terrain palette and Twin Inlet in the editor](editor.jpg)

Open **Editor** with **F3** or start directly with the included `World-Editor.cmd` (Windows) or `./World-Editor.sh` (Linux). For a source build, run `make -f games/breakwater/Makefile editor`. The equivalent launch argument after the program name is `-- --world-editor`.

### Make a first map

1. **Sample** opens Twin Inlet with two armies and bridged channels. **New** starts with a grass field, two cores, two Skiffs and a relay.
2. Choose **Terrain** and paint a water channel. Pick Bridge and paint a crossing at least three cells wide to give vehicles room. Use **Pathing** to see solid cliffs and water. Grass, sand, road and bridge tiles are walkable.
3. Choose **Units**, a team and a vehicle. **Mirror left and right** places an opposing copy as well. Shift-drag an existing piece to move it independently. A core or relay moves when placed again. The relay is neutral at the start.
4. Choose **Scenery** to add palms, crystals, cargo or lights. These decorations do not affect routing.
5. Press **F5** to replace the current skirmish with a fresh playtest. It uses the current draft without requiring a save. Press **F3** to return to your camera, edits and history. **Game** resumes the current match without applying further edits. **Island** resets the match to the original island and keeps the draft.
6. Save a `.bwmap` and share that file. Try [the walkthrough map](../../../games/breakwater/examples/Twin-Inlet.bwmap) for an extra aircraft per side. Open it with **Open** or drag the file onto the game. Import models through **Objects** to embed supported M3 and DDS assets. Model Bay choices remain local.

| Action | Controls |
| --- | --- |
| Objects, playtest, weapons and abilities, models, triggers | F4, F5, F6, F7, F8 |
| Terrain, units, scenery | 1, 2, 3 |
| Paint a stroke or place an item | Left mouse |
| Sample terrain or remove an item | Right mouse |
| Move one piece | Shift-drag |
| Connected fill, mirror | B, M |
| Tile grid, blocked tiles | G, P |
| Zoom, pan, fit | Wheel, middle-drag or arrows, Home |
| Undo, redo | Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z |
| New, open, save, save a copy | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S |

Each stroke, object library change or trigger edit gets one undo step. The editor retains 64 steps and marks unsaved changes with an asterisk. Save unfinished drafts freely. Before testing, the editor checks for one core per team, a relay, valid team sizes and clearance. The relay requires 5 × 5 walkable cells, buildings use their selected footprint, tanks require 3 × 3, and aircraft can start over obstacles. Red outlines mark blocked cells under a piece. Test your crossings in a match, since the pathing overlay shows tile types and does not prove a route exists between bases. Extremely confined bases can run out of deployment space. In that case the game refunds the cost of an unplaceable reinforcement.

### Map format and simulation

- [map_data.gd](../../../games/breakwater/godot/map_data.gd) reads UTF-8 JSON up to 46 MiB. The file carries `format` equal to `Breakwater`. Version 1 reads with standard templates. Version 2 adds the [object library and embedded assets](objects.md#implementation-and-tests). Version 3 adds [weapons and abilities](weapons.md#data-and-runtime). Version 4 adds [mission triggers and a wave toggle](triggers.md#map-format-and-runtime). Embedded art can carry [optional finish and action bindings](manager.md#implementation-and-tests). Terrain and decoration are each 22 strings of 44 digits. The top left cell is (0, 0). Tile (x, y) maps to (x − 21.5, y − 10.5) on the horizontal plane.
- Terrain IDs 0–5 are water, grass, sand, road, cliff and bridge. Decoration IDs 0–4 are empty, palm, crystal, cargo and lamp. Each `units` row contains [kind, team, x, y]. Kinds 0–4 are core, Skiff, Breaker, Kestrel and relay. Kind 5 is an Outpost and 6–24 are custom types. Team 0 belongs to the relay, team 1 is blue, team 2 is red. Embedded assets are read from memory and map fields do not execute scripts. New files are staged beside the destination before renaming.
- [world_editor.gd](../../../games/breakwater/godot/world_editor.gd) owns editing and history. [editor_panel.gd](../../../games/breakwater/godot/editor_panel.gd) draws the tool palettes. [map_board.gd](../../../games/breakwater/godot/map_board.gd) builds the same six-cell terrain chunks in the editor and test match.
- The local bridge appends map operations 9–12, object operations 13–15, power setup 16, live casting 17 and mission operations 18–22. BEGIN clears a pending draft. PAINT submits a horizontal run using selection as length, target as tile, and x and z as the first column and row. PLACE uses selection as team and target as kind. PLAY validates and starts the draft. [scenario.c](../../../games/breakwater/game/scenario.c) rejects malformed runs, duplicate objectives, overlaps and invalid placements before replacing a match. Edited terrain feeds the original routing grid. Orders, deployment and capture use the placed objectives. The network protocol and engine save files are unchanged.
- The [editor input tests](../../../games/breakwater/tests/world.gd) cover painting, history, file validation, mirrored editing, moving units, applying the draft and reopening it. The native suite tests a blocked water channel, cliffs, a bridge crossing, aircraft, custom deployment, capture and isolation from failed imports.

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
# Native match, Godot match, viewport controls, models and editor on Linux
make -f games/breakwater/Makefile check
# Existing engine integration tests with the full OpenRealm build dependencies
make test-sc2 test-sc2-engine opensc2
make test
```

The standalone tests verify ownership, target filters, flight over obstacles and ground units, formation spacing at map edges, hold and move, spending, refunds, ground capture, both win conditions and restart. [Combat tests](weapons.md#data-and-runtime) also exercise projectile impacts, status effects, equipment transfer and casting in Stormwatch. The Godot tests require the `BREAKWATER PASS` markers in `build/breakwater/*.log`. The controls test routes input through the viewport and checks that rendered and simulated positions agree at 10 FPS.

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
| Mission events, conditions and actions | [Trigger guide](triggers.md), [trigger_editor.gd](../../../games/breakwater/godot/trigger_editor.gd) and [triggers.c](../../../games/breakwater/game/triggers.c) |
| Formation spacing, reinforcement logic, AI and objectives | [game/battle.c](../../../games/breakwater/game/battle.c) |
| Editable statistics, limits, draft validation | [game/scenario.c](../../../games/breakwater/game/scenario.c) and [object guide](objects.md) |
| Projectile travel, shields, power effects and timers | [game/combat.c](../../../games/breakwater/game/combat.c) |
| Weapon and ability settings, assignments and previews | [godot/armory.gd](../../../games/breakwater/godot/armory.gd) and [godot/armory_editor.gd](../../../games/breakwater/godot/armory_editor.gd) |
| Targeting, command cards and effects | [godot/combat_hud.gd](../../../games/breakwater/godot/combat_hud.gd) and [godot/combat_fx.gd](../../../games/breakwater/godot/combat_fx.gd) |
| Coast and solid rock positions, map conversion and collision grid | [game/island.c](../../../games/breakwater/game/island.c) |
| Mouse and keyboard bindings, simulation clock, camera, selection | [godot/match.gd](../../../games/breakwater/godot/match.gd) |
| Edit shared M3 assets, DDS textures and action clips | [Model and Texture Manager](manager.md) and [model_manager.gd](../../../games/breakwater/godot/model_manager.gd) |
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

`BreakwaterSim.dispatch(operation, selection, target, x, z)` accepts five integers and returns JSON. Operations in [battle.h](../../../games/breakwater/game/battle.h) and `match.gd` must stay in sync. Ground coordinates are hundredths of a world unit. Slot 0 is the local client, slots 1 and 2 are cores, and slots 3 through 30 are mobile units and supporting structures. Bit `1 << slot` selects a vehicle. The host rejects friendly attack targets and filters selection by ownership. Increasing the cap above 14 per side requires a wider mask and a larger slot pool.

`RESET` initializes state. `MAP` returns shore points, rock circles and rules. `TRAIN` uses target 1 for a Skiff, 2 for a Breaker or 3 for a Kestrel on the original island. Edited maps also allow trainable custom IDs. Result 5 means no selected weapon can hit the target. Result 6 indicates a missing production building. `MOVE` and `ADVANCE` use coordinates, `TARGET` uses an enemy slot, `HOLD` uses the mask and `CANCEL` removes the last queued item. Only `STEP` advances time. A snapshot unit row contains slot, spawn serial, team, kind, x, z, angle in milliradians, health, maximum health, moving flag, last victim slot and altitude in hundredths of a world unit. Altitude is at index 11. [Combat fields](weapons.md#data-and-runtime) at indices 12–19 track energy, shield, stasis, overdrive, travel and three cooldowns. A new serial means the slot was reused. Zero health removes the visual unit. Victim 0 means no shot this tick. Team 0 is neutral, 1 blue and 2 red. `winner` stays 0 while playing.

The prototype supports one local player and a wave opponent, the original island and editable 44 × 22 maps. The original island has two ground classes and an aircraft class. Editor maps support up to 24 unit and building types, 64 shared weapons and abilities in total, 32 triggers and one capture point. Map files save initial layouts. Multiplayer, saved match progress, campaign links and construction are outside this version.
