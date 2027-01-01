# StarCraft 1.5 project

Keep this folder together. The game and editor both read `StarCraft-1.5.sc15`. Open **Project** with **F2** to browse exported files. Type a search, click a file and use **Copy path** to get the exact project-relative name. **F5** refreshes the browser. Press **Esc** to return to the map, where **F5** saves and starts a test match.

## Where files go

| Folder | What belongs here |
| --- | --- |
| `Assets/Models` | Exported units, vehicles, buildings, portraits, resources, props and projectiles |
| `Assets/Textures` | Shared textures, including unit, building, terrain, effect and UI art |
| `Assets/Animations` | Separate animation exports. Keep embedded animations in their model. |
| `Assets/Effects` | Weapon, ability and environment visuals |
| `Assets/Terrain` and `Assets/Doodads` | Tilesets, cliffs, ramps, water, lava and placeable scenery |
| `Assets/UI` | Icons, portrait artwork, HUD, menus, fonts and loading screens |
| `Assets/Audio` and `Assets/Cinematics` | Music, ambience, voices, sounds and movies |
| `Data` | Definitions for units, buildings, resources, factions, weapons, armor, abilities, effects, behaviors, upgrades, tech trees, rules, economy, items, players, AI, campaigns, sound sets, localization and UI |
| `Maps/Editor` | Editable maps and the startup map |
| `Maps/Tests`, `Maps/Skirmish`, `Maps/Campaign` | Additional native maps for direct launch |
| `Scripts` | Trigger, mission, AI and shared library source |
| `Source` | Editable Blender scenes, textures, audio masters, concepts and references. Excluded from the registry. |

For a unit, keep the editable scene in `Source/Blender/Units/Scout.blend`. Export to `Assets/Models/Units/Scout/Scout.mdx` and keep its referenced textures together or use consistent project-relative texture paths. Put its future unit record in `Data/Units`. Preserve file name case across platforms.

The registry discovers files recursively. It does not convert models, create unit types, apply balance values or execute loose scripts. Phase 1 uses the inherited Warcraft III simulation and art for test matches. Use the Ability Editor to embed supported ability artwork into a map.

## Terrain package

The [encrypted terrain archive](Source/Terrain/README.md) holds the eight tilesets, authoring sources and test scenes. Follow the linked instructions to verify the parts and extract into a private working copy. The game and editor skip `Source`. Keep the unpacked files out of public commits.

- `Assets/Terrain` separates Tilesets, Cliffs, Ramps, Water and Lava.
- `Data/Terrain` holds import paths, runtime mappings and scene definitions.
- `Maps/Tests/Terrain` holds eight flat material studies and 41 ramp, shoreline and route selection tests.
- `Source/Blender/Terrain`, `Source/Textures/Terrain` and `Source/Reference/Terrain` hold the working files and reference captures.

For the revised editor and player, open `Verification/Transitions` inside the extracted archive. Its comparisons show ground, water and lava on every tileset. The [terrain integration notes](../../../docs/games/starcraft-1.5/README.md#terrain-transitions) explain how to use the material and bank settings.

## Terran models

The [six encrypted Terran packages](Source/Models/Terran/README.md) include unit and hero variants, buildings, add-ons, portraits, textures, model data and Blender sources. Each group can be extracted independently. See the guide for checksums and private import instructions.

## Battle interfaces

The [encrypted battle UI package](Source/UI/README.md) includes Terran, Protoss and Zerg overlays, shared animated cursors, the Blender source and a gameplay preview. Use the faction launchers to choose a skin for a session. See the linked guide for download and verification steps.

For a private editor setup, import the exports under `Assets/UI`, the layout and mappings under `Data/UI`, and the Grease Pencil source under `Source/UI`. Keep extracted files out of public commits.

## Change the startup map

1. Use **Save As** to create a new map in `Maps/Editor`.
2. Close the editor and set `entry=` in `StarCraft-1.5.sc15` to that file name, including `.w3x` or `.w3m`.
3. Reopen the project. The editor and standalone now start with the new map.

Keep installation MPQs outside this project. A portable build has a separate `Data` folder beside `Project` for them. The `Project/Data` folder is reserved for your game definitions.
