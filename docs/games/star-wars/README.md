# Star Wars desktop project

The [project folder](../../../games/star-wars/Project/README.md) contains the manifest, working directories and a native two-player map, Crosswind. The editor and standalone share the WC3 simulation, renderer, map formats and [World Editor](../warcraft-3/world-editor.md). Units, rules and HUD still come from WC3. No faction packages are installed.

## Build and open

Use the [desktop prerequisites](../../../README.md#build). Run these commands from the repository root. On Windows, use MSYS2 and keep the required runtime DLLs beside the executables.

```sh
make -j2 star-wars-pair
build/bin/star-wars-editor --list
build/bin/star-wars --check
build/bin/star-wars-editor
```

The editor can work offline with palette swatches. **F2** opens the project browser. **F5** refreshes the browser or, after **Esc** returns to the map, starts a test match. **Ctrl+L** toggles the low-load playtest preset.

For the standalone or a full playtest of Crosswind, supply an extracted installation containing `War3.mpq`, `War3Local.mpq`, `War3Patch.mpq` and `War3x.mpq`. Both programs look for `-data DIR` first, then `WARCRAFT_III_PATH`, then `../Data` relative to the executable directory. Keep this separate from the project's game definitions.

```sh
export WARCRAFT_III_PATH="/path/to/extracted/MPQs"
p=games/star-wars/Project
build/bin/star-wars -project "$p/Star-Wars.swproj" --lookup Maps/Editor/Crosswind.w3x
build/bin/star-wars-editor -project "$p" -map Crosswind -tft
build/bin/star-wars -project "$p" +map Maps/Editor/Crosswind.w3x
```

## Discovery and ownership

- `-project` accepts a directory or a path to `Star-Wars.swproj`. Without it, both programs check for a manifest in `../Project` relative to the executable, then use `../../games/star-wars/Project`. Custom build layouts may need an explicit path.
- `project.c` expects one `format=1` and one `entry=Crosswind.w3x` line, substituting the desired filename. Use 1–31 ASCII letters, digits, underscores or hyphens for the stem. The file must exist in `Maps/Editor` with matching case and contain native terrain and map metadata. A `.w3m` selects classic data and a `.w3x` selects expansion data.
- The registry sorts project-relative paths under `Assets`, `Data`, `Maps` and `Scripts`. Lookups ignore ASCII case and return disk spelling. Dotfiles and `.tmp` files are excluded. Links, case collisions and truncated paths fail validation. Paths use forward slashes and must fit the engine's 255-byte name limit. A failed refresh preserves the previous snapshot. A successful refresh invalidates old item pointers.
- `game.mk` sets `BZ_GAME` from `SW_ID` for both programs. This controls the in-tree project path, the standalone's configuration directory and the executable the editor starts. The dedicated build installs shared fonts and seeds `share/star-wars` from WC3 defaults. Other games keep their usual install targets.
- After argument and config parsing, `Project_Startup` resolves the map and mounts the project as a loose directory before the installation. Archive priority stays unchanged. The editor keeps the art and import catalog on the installation path. Native saves, imported copies, external-change checks and reopening use the project path.
- The editor passes the project, edition, map and archive path to its sibling executable. The regular WC3 editor still launches `openwarcraft3`. Network messages, map serialization and save formats are unchanged.

## Terrain transitions

The renderer and editor still support material-aware transitions. Supply the relevant terrain files in the palette archives used for testing. The project registry alone does not select a tileset.

- With no `TerrainArt/GroundEdges.txt` marker, ground rendering follows the default layer selection. A marker starting with `blend-v1` enables blending only for materials present on the quad. `R_W3GroundMask` uses the lowest present material as the opaque base. The other layers use corner bits NW 8, NE 4, SW 2 and SE 1.
- `terrain_ground` in `games/warcraft-3/editor/art.c` previews those masks on the extended atlas. The editor uses a schematic liquid overlay. Check depth and banks in the client.
- A marker such as `bank-v1 046` also specifies zero-based slots for the lower landing, upper landing and ramp tread. Adapt the three digits to the active palette. `R_W3MaterialEdges` in `games/warcraft-3/renderer/w3m/r_war3map_ground.c` builds a visual lookup that preserves water, ramp and tread corners. `R_ResetGroundTextures` clears it between maps.
- A bank needs a square `TerrainArt/GroundBank.blp` up to 512 pixels wide and one spare ground layer. Maps using all 16 slots skip the bank. This pass leaves collision, movement and terrain heights unchanged.

Use `+set r_report_ground 1` before `+map` to log triangle counts and bank activation. Counts include the bank and exclude separate liquid, cliff and unit geometry.

## Regression tests

```sh
make test-star-wars
make test-wc3-editor
make test-assets build/bin/test_renderer_model
build/bin/test_renderer_model 'renderer_terrain*'
make test
```

The project tests check the manifest, registry, map validation, save and reopen behavior, and installation isolation. On Linux, the offline launch test uses empty archive files so the editor starts its sibling and the game stops at archive validation. The renderer test `renderer_terrain.material_edges_skip_unpainted_slots` covers missing slots, an opaque nonzero base and a three-material junction.

For the optional full Linux playtest, use a working OpenGL display or SDL's offscreen driver and a writable temporary directory.

```sh
STAR_WARS_TEST_DATA="$WARCRAFT_III_PATH" make test-star-wars
```

This starts the default map on a dedicated server and tests F5 with another map and edition, a stale installation map and a project path containing spaces. It checks server and client startup, screenshot output and isolation of the archive folder.
