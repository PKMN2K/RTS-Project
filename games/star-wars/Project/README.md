# Star Wars project

Keep `Star-Wars.swproj` beside the five project folders. The [editor and standalone](../../../docs/games/star-wars/README.md) open `Maps/Editor/Crosswind.w3x` by default. This two-player map uses the existing Warcraft III simulation, units and HUD. The workspace is ready for new art, game data and scripts.

## Where files go

| Folder | Contents |
| --- | --- |
| `Assets/Models` | Exported units, vehicles, buildings, portraits, resources, props and projectiles |
| `Assets/Textures` | Shared unit, building, terrain, effect and interface textures |
| `Assets/Animations` | Standalone animation exports. Keep embedded animations in their model. |
| `Assets/Effects` | Weapon, ability and environment effects |
| `Assets/Terrain` and `Assets/Doodads` | Tilesets, cliffs, ramps, water, lava and placeable scenery |
| `Assets/UI` | Icons, portrait art, HUD, menus, fonts and loading screens |
| `Assets/Audio` and `Assets/Cinematics` | Music, ambience, voices, sounds and movies |
| `Data` | Definitions for factions, players, units, buildings, weapons, armor, abilities, effects, behaviors, items, upgrades, tech trees, rules, resources, economy, terrain, AI, campaigns, localization, sound sets and UI |
| `Maps/Editor` | Editable maps, including the startup map |
| `Maps/Campaign`, `Maps/Skirmish` and `Maps/Tests` | Other native maps, including terrain studies under `Maps/Tests/Terrain` |
| `Scripts` | Triggers, missions, AI and shared libraries |
| `Source` | Working files, model packages, Blender scenes, textures, audio masters, concepts, references and interface art |

Use `Source/Models/Shared` for faction-independent models. Its six folders cover aircraft, buildings, ground vehicles, infantry, infantry heroes and vehicle heroes. A faction can have its own folder alongside `Shared` with the same categories. Keep terrain work in `Source/Terrain` and the terrain subfolders under `Blender`, `Textures` and `Reference`.

## Browse and test

Press **F2** in the editor to search by name or path. Select **Copy path** to copy the project-relative path. **F5** refreshes the browser. Press **Esc** to return to the map, where **F5** saves changes and launches a test match.

The browser indexes exports under `Assets`, `Data`, `Maps` and `Scripts`. It skips `Source`, hidden files and temporary files. Adding a file to the index does not register a new unit, apply rules or run scripts. Keep installation archives separate from `Project/Data`.

## Change the startup map

1. Use **Save As** to create a map in `Maps/Editor`.
2. Close the editor and change the `entry=` line in `Star-Wars.swproj` to the exact filename, including `.w3x` or `.w3m`.
3. Reopen the project. Both programs use the new entry.
