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

## Test on a smaller laptop

Launch `build/bin/worldeditor -data "$data" -tft --low-load` or toggle **Low load**
with Ctrl+L on the map screen. The next F5 test uses a separate
`openrealm-low-load.cfg`, a 30 FPS ceiling, smaller model textures where the
asset provides mipmaps, earlier mesh simplification and no unit shadows.
The 1280×720 interface stays sharp while the 3D view renders at 960×540.
The toggle applies to both editions and leaves the saved map unchanged.
Close the match, toggle again and press F5 to compare with regular settings.
The editor fits its initial window to the available desktop.

See [performance measurements](performance.md) for the equivalent standalone
command and [model texture memory](memory.md#model-texture-memory) for asset advice.
Keep the Windows DLLs next to both executables when packaging a portable build.

## Create a spell and try it in a match

Launch the editor with an encounter near the first player's base.

```sh
build/bin/worldeditor -data "$data" -tft --spell-demo --spells
```

Use `-roc` for Reign of Chaos. This command creates a new SpellLab project in memory or reopens the existing one. Add `-map AnotherName` to start fresh. Choose **Spells** or press Ctrl+B on any new or imported map.

1. Choose Q, W, E or R. Click the name to replace it. Choose **Grant to** to assign a spell to the matching units for all active players. Set it to **Disabled** to leave that slot out. The first visit offers four presets. **Reset preset** replaces the selected slot only.
2. Set the cast target, eligible side, ground or air layer, mana cost, cooldown, range and delivery. Homing requires a unit. A self cast is instant. A point has no primary unit unless a projectile intercepts one.
3. Select an effect row. Change **Action** to add an effect. Shift-click a number's plus or minus button to change it by ten steps. Use **Up** and **Down** to change processing order and **Clear** to remove a row.
4. Choose **Apply to map** to commit the draft as one undo step. Escape discards the draft. Save with Ctrl+S or press F5 to save and launch the game. Return to the editor after the match to adjust values and test again.
5. In SpellLab, select a red Rifleman near the Town Hall. Use the lower command buttons to cast on the blue Grunts, a nearby patch of ground or an injured ally. The examples cost zero mana because Riflemen have no mana pool. Use a hero or a mana user to experiment with costs.

| Slot | Example | Behavior |
| --- | --- | --- |
| Q | Cinder Bolt | Follows an enemy, deals 65 damage and stuns for 1.2 seconds. |
| W | Ember Field | Lands at the chosen point. Deals 22 damage to up to 12 enemies within 250 units every 0.7 seconds for four pulses. |
| E | Life Surge | Heals up to five injured allies for 55 each, jumping up to 300 units per hop. Restores 20 mana to the caster if it has room. |
| R | Arc Lance | Hits the first eligible enemy on the line for 85 damage. After 0.2 seconds, drains 35 mana from up to six enemies within 150 units of impact. |

### Combining effects

Each of the four slots has five independent effect rows. Each row can deal damage, heal, stun, burn mana or restore mana. **Apply to** selects the primary unit, the caster, a circle at impact, or a chain starting there. **Affects** controls friend and enemy filtering independently on each row. **Only if** checks the recipient's current health, mana, stun state or hero status. Conditions run before target selection and again before application. An ineligible unit does not consume a jump.

For a conditional combo, reset Cinder Bolt and change its stun row to **Only if** > **HP below 50%**. The damage lands first. A target pushed under half health by the hit will be stunned. Move the stun row above damage to check health before the hit instead.

Delay begins at impact. Each row fires one to ten times at its own interval. Time advances in tenths of a second for authored settings. The game processes due pulses in chronological order, breaking ties from top to bottom. Each area search takes up to 24 of the nearest valid units. Each chain hop starts at the last recipient and skips units already visited that pulse. Areas stay at impact and check current occupants on each pulse.

An instant spell resolves at cast time. A homing missile follows its original target and stops if it becomes invalid. Ballistic fire locks the destination at launch, so a unit can dodge a direct hit. Intercept sweeps the distance traveled each simulation step against eligible unit footprints. Terrain and trees do not block these spells. Missiles time out after 30 seconds. The game checks spell shields on targeted missiles at impact.

### Map and runtime details

The optional `openrealm.spells` member is a 344-byte OSP1 record. The existing ORE1 document and the scenario's native spell data stay separate. Maps without this member keep their original behavior. These extra spells require the paired OpenRealm game. Keep the same map revision when resuming a match.

The ranged, melee and worker groups use the unit IDs in the new-map placement palette. Heroes and non-building mana users use game data. The game grants spells on spawn. Existing commands can compete for command-card space or hotkeys. Reserve the lower row and the spell IDs Zs01 through Zs04. Conflicting spell definitions disable the custom set and produce a diagnostic. Map scripts can issue a string order such as `call IssueTargetOrder(caster, "Zs01", enemy)` or `call IssuePointOrder(caster, "Zs02", x, y)` on a unit that has the matching spell. The editor supplies presets and a fixed effect vocabulary. It has no general-purpose trigger graph, custom missile art importer or automatic AI casting policy.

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
- Imported object data, triggers, cameras, localized strings, scripts, shadows and baked minimap images are retained as supplied. The editor stores spell definitions separately from terrain and pathing changes. It does not regenerate baked images or change a campaign's mission sequence.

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
build/bin/worldeditor -data "$data" -tft --spell-demo --spells --capture spells.bmp
build/bin/worldeditor -data "$data" -roc --spell-demo --smoke
build/bin/worldeditor -data "$data" -tft --spell-demo --smoke
build/bin/worldeditor -data "$data" -roc -map AlderFord --example
build/bin/worldeditor -data "$data" -roc -map AlderFord --capture overview.bmp
build/bin/worldeditor -data "$data" -roc -map AlderFord --smoke
build/bin/worldeditor -data "$data" -tft -map AlderFord --smoke
```

The default unit suite runs without a display or game data. The optional test-wc3-editor-archives target raises or lowers a vertex, saves a temporary copy, verifies its contents and reopens every installed map. It passed for 91 .w3m and 209 .w3x maps on the 1.31 data set. This checks the files and does not simulate each mission. It independently reads the saved info, pathing and script members. The optional smoke commands create the example if absent, then run the same game launch with a hidden window, screenshot at frame 64 and limit of 85 frames. Verify G_ClientBegin, the screenshot, the chosen faction and the absence of script errors in the game log. The 1.31 data may report existing GammaNotch, GammaNotchLabel, ResolutionValue, SpellFilterLabel and SpellFilterValue bindings in the options UI.
