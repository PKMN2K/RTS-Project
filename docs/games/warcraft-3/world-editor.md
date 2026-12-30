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

## Make an ability and playtest it

Select **Abilities** or press **Ctrl+B** on a new or imported map. A new project opens the template picker. Choose a template or **New ability from scratch**. Only the selected command slot is enabled. To try a map with all four examples already assigned and nearby opponents, run the following command with your archive directory.

```sh
build/bin/worldeditor -data "$data" -tft --spell-demo -map AbilityLab --spells
```

Use `-roc` for Reign of Chaos. This opens an existing project of the same name and edition if one exists. Choose a fresh name to start another experiment.

1. Choose **Q**, **W**, **E** or **R**. Click a block in the diagram to see just its settings.
2. Under **Button**, name the ability, select an icon, set **Grant to** and optionally type a tooltip. Leave the tooltip empty for a description that follows your edits. The name limit is 23 characters and the tooltip limit is 63. Choose **Disabled** to remove a command while keeping its settings.
3. Under **Targets**, choose a unit, a point or the caster. Set the side for unit targeting or interception. The ground and air filter applies to recipients other than a direct Caster effect. Under **Casting**, set mana, cooldown, range and delivery. Homing needs a unit. Self casts are instant.
4. Click an effect to edit it, or choose **+ Add effect** and pick an action. Select a value to type a number or choose from a list. Shift-click a stepper to move ten steps. **Show problem** takes you to the first invalid ability. Fix it before applying.
5. Under **Visuals**, set the projectile and impact separately. Instant delivery skips the projectile. Changing the art leaves combat values and the command icon alone.
6. Press **F5** to apply the draft, save the map and launch a test match. **Apply to map** returns to the editor without writing the map to disk. Press **Ctrl+S** there to save. Close a running match before retesting.
7. Select a red Rifleman near the Town Hall in the example map. Try Q on a blue Grunt, W on nearby ground or E on an injured ally. The examples cost zero mana because Riflemen have no mana pool. Use a hero or a mana user to experiment with costs.

**Undo** and **Redo** work inside a draft with Ctrl+Z and Ctrl+Y. Escape closes a picker or text edit first. Canceling a changed draft asks for confirmation. The applied draft is a single undo step in the map. A template replaces only the selected slot and detaches it from shared parts.

| Slot | Example | Behavior |
| --- | --- | --- |
| Q | Cinder Bolt | Follows an enemy, deals 65 damage and stuns for 1.2 seconds. |
| W | Ember Field | Lands at the chosen point. Deals 22 damage to up to 12 enemies within 250 units every 0.7 seconds for four pulses. |
| E | Life Surge | Heals up to five injured allies for 55 each, jumping up to 300 units per hop. Restores 20 mana to the caster if it has room. |
| R | Arc Lance | Hits the first eligible enemy on the line for 85 damage. After 0.2 seconds, drains 35 mana from up to six enemies within 150 units of impact. |

### Reuse part of an ability

Choose **Targets**, **Casting**, **Effects** or **Visuals** and click **Reuse from...**. Pick another slot and choose **Copy once** for independent settings, or **Link** to share future edits in either direction. The inspector lists all other affected keys. **Make independent** keeps the current values and separates this slot. An Effects link shares the entire ordered list. Each button keeps its own name, command key, unit assignment, icon and tooltip.

Try making R a lightning version of Q. On R, link **Targets** to Q, then link **Casting** and **Effects** to Q. Leave R's visuals and button alone. Increase the damage on Q and check the value on R. Select **Make independent** on R's Effects block and change its stun duration. Q retains its original stun and the two slots still share targeting and casting.

### Combining effects

Each of the four slots has up to five effect rows. Each row can deal damage, heal, stun, burn mana or restore mana. **Apply to** selects the primary unit, the caster, a circle at impact, or a chain starting there. **Affects** controls friend and enemy filtering independently on each row. **Only if** checks the recipient's current health, mana, stun state or hero status. Conditions run before target selection and again before application. An ineligible unit does not consume a jump.

For a conditional combo, reset Cinder Bolt and change its stun row to **Only if** > **HP below 50%**. The damage lands first. A target pushed under half health by the hit will be stunned. Move the stun row above damage to check health before the hit instead.

By default, delay begins at impact. Each row fires one to ten times at its own interval. Time advances in tenths of a second for authored settings. The game processes due pulses in chronological order, breaking ties by wire dependencies and then row order. Each area search takes up to 24 of the nearest valid units. Each chain hop starts at the last recipient and skips units already visited that pulse. Areas stay at impact and check current occupants on each pulse.

An instant spell resolves at cast time. A homing missile follows its original target and stops if it becomes invalid. Ballistic fire locks the destination at launch, so a unit can dodge a direct hit. Intercept sweeps the distance traveled each simulation step against eligible unit footprints. Terrain and trees do not block these spells. Missiles time out after 30 seconds. The game checks spell shields on targeted missiles at impact.

### Wire effects together

The guided diagram and **Wiring** edit the same draft. Start with a template, then open **Wiring** at the top of the Ability Editor. The blue **Impact** card is where the spell starts its effects. Each ability can use five effect cards. Targeting, casting and visuals stay in the guided inspector.

1. Choose **+ Add effect** and pick an action. A new card starts connected to Impact. Drag the body to move a card, or click it to edit the action. **Tidy up** restores the default positions.
2. Drag a gold output at the bottom of one card to a top input on another. You can also click the two sockets in order. Escape cancels a pending wire. A card can feed several others. The first effect wire replaces a direct connection from Impact.
3. Connect two outputs to the same input to wait for both. **After inputs** adds a delay after the last incoming pulse. The time on the card is its first scheduled pulse measured from impact. Conditions filter recipients, so a pulse that finds no eligible unit still advances the sequence.
4. Repeat a connection to remove it, or right-click an input to clear its wires. Connect Impact to that input to make it start directly again. **Reset wires** reconnects all cards to Impact. Ctrl+Z reverses each change. Use **Pulses** for repetition. The editor rejects loops and points out unconnected cards before applying.

Try giving Cinder Bolt two damage pulses at a 0.3 second interval. Add a third action and wire both damage and stun into it. It starts at 0.3 seconds with zero additional delay. The stun's duration affects the recipient, while the wire follows the timing of the stun pulse. To wait for the stun to wear off, set the extra delay accordingly.

**Guided view** keeps the graph. Moving a row up or down carries its wires with it. Duplicating a card copies its inputs. Deleting a card removes its wires and reconnects any resulting orphans to Impact. An Effects link shares the graph and positions. Choose **Make independent** to experiment on just one ability.

### Import your own art

- Choose **Button → Import icon** for a PNG, TGA or classic BLP1 image. The preview appears on the button and command tab. Choose a built-in icon to switch back.
- Choose **Visuals → Import MDX** under either **Projectile model** or **Impact model**. Use classic binary MDX version 800. Keep any custom PNG, TGA or BLP1 textures beside the MDX, using the filenames referenced by the model. The importer checks the installed archives first. References to installed textures stay in place, so players need those archives. Models with missing local textures show the filename to supply. Test model animation, scale and appearance with F5.
- Drop a file into the import panel or paste its path with Ctrl+V. Windows also offers **Browse**. The importer checks the model container and texture table. Use trusted models. It does not validate every animation or particle track.
- Replace an import or select its built-in alternative to remove it. Undo restores the previous choice. A Visuals link shares both models. Command icons belong to their own buttons.
- Press **Apply to map** and save. The map embeds the models and local textures, so the original files can move. Identical assets share one entry. Original files are left untouched. Each input file is limited to 8 MiB, images to 1024 × 1024 pixels, and embedded ability art to 48 MiB and 128 files per map. The editor converts local images to 32-bit TGA before counting the map budget.

### Map and runtime details

The optional `openrealm.spells` map member stores the authoring data. Scenarios without it keep their original behavior. The ORE1 map document, imported scenario data, game save layout and network protocol are unchanged. Use this editor and its matching game together. Keep the same map revision when resuming a match.

- `common/editor_spells.h` defines the byte layout. OSP1 maps have a four-byte tag and four 85-byte rows. The editor preserves these 344 bytes until an ability draft is applied. OSP2 uses the same row layout followed by four 70-byte records for 624 bytes total. The editor preserves both older formats until a draft is applied. OSP3 appends four 18-byte graphs and twelve 60-byte visual references for 1,416 bytes total. Older builds cannot read OSP3. Save a separate copy if you need the original.
- Each graph contains a wiring flag, five incoming bit masks and six pairs of coordinates in four-pixel units. Bit 5 denotes Impact. Bits 0 through 4 identify predecessor rows. With wiring off, every active row starts from Impact. `ore_plan` validates the graph and calculates first-pulse deadlines and stable execution order. The desktop editor and game use the same calculation.
- `editor/media.c` stores imported files under generated `OpenRealm\FX\` names in the map. Only referenced files and their local texture dependencies are written. Map history stores references to immutable payloads. Imported terrain projects retain unrelated scenario files.
- Each slot owns the name, grant group and icon in its row, plus the tooltip in its own record. The first four bytes of each record select the casting, targeting, effects and visuals records independently by zero-based pool index. References address data directly. They never follow other references. The next two bytes select the missile and impact. The final 64 bytes hold the terminated tooltip. A private copy uses a free record in that pool when a shared record splits. A disabled slot may still share data.
- `editor/spell_panel.c` owns the draft. `ore_decode` checks the length against the tag. `ore_problem` validates all raw indices before checking each resolved ability. The editor archive, terrain copy and game loader use the same checks. `game/skills/s_authored.c` resolves records into individual commands at installation. Gameplay never follows an editor link during a cast.
- Use `make test-wc3-editor` for native and imported map history, malformed records and SDL input tests. The panel test uses the dummy video driver. Run `make test-wc3-engine WC3_PATTERN='wc3_spell.authored*'` to check grants, targeting, orders, costs, projectiles, timing and effects in both editions.

The ranged, melee and worker groups use the unit IDs in the new-map placement palette. Heroes and non-building mana users use game data. The game grants spells on spawn. Existing commands can compete for command-card space or hotkeys. Reserve the lower row and the spell IDs Zs01 through Zs04. Conflicting spell definitions disable the custom set and produce a diagnostic. Map scripts can issue a string order such as `call IssueTargetOrder(caster, "Zs01", enemy)` or `call IssuePointOrder(caster, "Zs02", x, y)` on a unit that has the matching spell. Wires schedule effect actions within one ability. Arbitrary map triggers and automatic AI casting remain outside this editor.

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
- Imported object data, triggers, cameras, localized strings, scripts, shadows and baked minimap images are retained as supplied. The editor stores ability definitions separately from terrain and pathing changes. It does not regenerate baked images or change a campaign's mission sequence.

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
