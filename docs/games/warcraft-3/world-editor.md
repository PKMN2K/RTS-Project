# OpenRealm World Editor and game

Build the two native desktop applications from the repository root. The editor uses SDL2 and the same MPQ reader and writer as the game. Keep both executables in the same bin directory, with the fonts directory beside them and the lib and share directories one level up.

```sh
make -j4 wc3-pair
data="/absolute/path/to/Warcraft-III-MPQ"
build/bin/worldeditor -data "$data" -roc
build/bin/worldeditor -data "$data" -tft
```

Point both programs at the same writable folder containing War3.mpq, War3Local.mpq, War3Patch.mpq and War3x.mpq. See the [source archive instructions](../../../Source%20Files/README.md) for assembly. The editor reads the palette from War3.mpq. Without it, colored swatches allow offline editing. The game needs the extracted data.

## Make and test a map

1. Start with AlderFord or select **New** for a grass map with two starts and mines. Select Reign of Chaos for a .w3m or The Frozen Throne for a .w3x. Names accept up to 31 ASCII letters, digits, underscores and hyphens.
2. Paint with the left button. Choose a diameter of 1, 3 or 5 for terrain, trees and the eraser. Drag the right button to remove objects. A drag counts as one of 64 undo steps. Use the wheel to zoom, middle drag to pan, G for the grid and Home to fit the map.
3. Select the player or computer and change its race. Worker, melee, ranged and production building choices follow that race, including earlier placements. Set starting location moves that player's start. Keep a nearby mine, space for buildings and a land route between starts.
4. Save with Ctrl+S. Press F5 or **Test Map** to save any changes, check the archive and launch a separate game process. Editing can continue during play. Close the game and use F5 again to reload changes. Live matches keep their initial map.
5. Use Ctrl+O to reopen an editor map by name and edition. The dialog lists up to six entries and supports typing any name. Ctrl+N makes a new map, Ctrl+Shift+S saves a copy, Ctrl+Z undoes and Ctrl+Y redoes.

Both applications use the same file. For a direct launch of a saved map, run one of the following commands.

```sh
build/bin/openwarcraft3 -data "$data" -roc +map Maps/Editor/AlderFord.w3m
build/bin/openwarcraft3 -data "$data" -tft +map Maps/Editor/AlderFord.w3x
```

## Import an existing map

1. Click **Import** or press Ctrl+I. Pick the edition and type part of the map name, such as `bootybay` or `echoisles`. Page Up and Page Down move through results. Press Enter to import the selected map. You can also drag a loose .w3m or .w3x file into the window.
2. Pick a texture from that map's own palette. Right click on the terrain to sample a tile. Paint with the left button. Raise and Lower change elevation once per vertex per stroke. Use the wheel to zoom in on a start and middle drag to pan.
3. Use **Show overlay** to inspect pathing. Red marks blocked ground movement and amber marks blocked construction. The movement and building brushes set or clear those flags independently. Terrain texture painting leaves pathing unchanged.
4. Save As gives the copy a name. Save or F5 accepts the proposed name and writes under Maps/Editor. Reopen that project with Ctrl+O and the matching edition. Imported files keep their original internal scenario titles. A test match runs the copied map's own script.

The installed-map browser reads up to 1,024 unique maps under Maps in War3Patch.mpq, War3x.mpq and War3.mpq. The command line accepts an installed path with forward slashes or a loose file path. Use a fresh name for a new import.

```sh
build/bin/worldeditor -data "$data" -import 'Maps/(2)BootyBay.w3m' -map Harbor
build/bin/worldeditor -data "$data" -import 'Maps/FrozenThrone/(2)EchoIsles.w3x' -map Islands
build/bin/worldeditor -data "$data" -import "/path/to/map.w3x" -map IslandsCopy
build/bin/worldeditor -data "$data" -tft -map Islands
```

### How terrain copies preserve the scenario

- `editor/terrain.c` reads classic MPQ archives up to 96 MiB with an optional HM3W prefix. It requires a complete list of named scenario files. Incomplete lists, ambiguous names, unsupported archive versions and mismatched grids are rejected. Each individual member is limited to 96 MiB, the combined payload to 288 MiB and the block table to 4,096 entries.
- W3E v11 records use seven bytes. The southwest vertex of the painted cell holds the four-bit ground index. The height tools change the little-endian elevation by 32 units per stroke. The original flags, variation, cliff levels and water fields survive. Maps can be rectangular up to 480 by 480 tiles. The 16 ground slots and the cliff list have separate limits. Turtle Rock uses 17 cliff entries and the game allows 256.
- WPM v0 has four pathing cells per axis for each terrain tile. The editor modifies only bit 0x02 or 0x08 across that 4 by 4 region. Undo snapshots include each touched vertex and its pathing region once per drag, capped at 64 strokes or 32 MiB.
- The overview resolves terrain art via TerrainArt/Terrain.slk. It approximates water, elevation and tree cover. Blue circles show player starts, gold circles show mines and small white points show units when zoomed in. Placement markers are a read-only preview of supported W3do v7/v8 records. Scripts may spawn or move objects during play.
- The editor rebuilds the archive with fresh bookkeeping and a five-byte openrealm.terrain marker containing ORT1 and the edition. The source archive stays untouched. The copy has no publisher signature. The editor compares every output payload with the expected bytes before publishing the temporary file and checks the last saved disk image before replacing it.
- Imported object data, triggers, cameras, localized strings, scripts, shadows and baked minimap images are retained as supplied. This pass edits terrain and pathing only. It does not regenerate baked images or change a campaign's mission sequence.

## New map scope and disk contract

This version authors 48 by 48 two-player Lordaeron Summer melee maps. The four-cell camera margin leaves 40 by 40 playable cells. It supports one object per cell and a four-neighbor connectivity check. The game handles precise collision, building footprints and movement. Starting areas and economy balance need playtesting. The overview uses tile samples, command icons and schematic trees and water. Game lighting, slopes and fog appear in Test Map.

Use Save As to rename a project. Custom object editing, trigger editing, campaign editing, cliff tools, 3D previews and live synchronization are outside this version.

- `editor/document.c` owns the history, templates and validation. Index zero is southwest. Cell centers are 128 world units apart. Zero is empty in the object array. Bit 5 selects player two for owned objects.
- `editor/archive.c` emits a single MPQ with W3I v18 or v25, W3E v11 terrain, a 192 by 192 WPM, tree and unit placements and war3map.j. The script configures slots, races and teams, creates mines and extra troops, and calls the melee startup, AI and victory functions in the installed scripts.
- The additional openrealm.editor member contains ORE1, an edition byte, two race indices and the terrain and object arrays. Loading checks the member list and regenerated members. Saving writes a temporary sibling, verifies it, checks the previous document and replaces the target. If an external edit conflicts, preserve both versions with Save As. Check for an interrupted save before clearing a stale .tmp.
- `editor/launch.c` starts the sibling game with a relative map command. The data directory is a separate argument and can contain spaces. No archive password, host-specific paths or game data are embedded.

## Checks

```sh
make test-wc3-editor
make test-wc3-editor-archives WC3DATA="$data"
make test
build/bin/worldeditor -data "$data" -roc -map AlderFord --example
build/bin/worldeditor -data "$data" -roc -map AlderFord --capture overview.bmp
build/bin/worldeditor -data "$data" -roc -map AlderFord --smoke
build/bin/worldeditor -data "$data" -tft -map AlderFord --smoke
```

The default unit suite runs without a display or game data. The optional test-wc3-editor-archives target raises or lowers a vertex, saves a temporary copy, verifies its contents and reopens every installed map. It passed for 91 .w3m and 209 .w3x maps on the 1.31 data set. This checks the files and does not simulate each mission. It independently reads the saved info, pathing and script members. The optional smoke commands create the example if absent, then run the same game launch with a hidden window, screenshot at frame 64 and limit of 85 frames. Verify G_ClientBegin, the screenshot, the chosen faction and the absence of script errors in the game log. The 1.31 data may report existing GammaNotch, GammaNotchLabel, ResolutionValue, SpellFilterLabel and SpellFilterValue bindings in the options UI.
