# StarCraft 1.5 desktop project

The [project directory](../../../games/starcraft-1.5/Project) is the editable workspace. The native pair uses the inherited simulation, map formats, renderer and [World Editor](../warcraft-3/world-editor.md). Crosswind is a two-player test map with two routes around a central lake. The initial game still uses WC3 units, rules and HUD. No retail archives are bundled with the desktop pair.

## Build and open

Use the repository's desktop build prerequisites and run these commands from the repository root. On Windows use the MSYS2 build environment and keep runtime DLLs beside the executables.

```sh
make -j2 sc15-pair
export WARCRAFT_III_PATH="/path/to/extracted/MPQs"
build/bin/starcraft15-editor
build/bin/starcraft15
```

The editor can work offline with palette swatches. The game and F5 need your extracted archive folder with War3.mpq, War3Local.mpq, War3Patch.mpq and War3x.mpq for the supplied map. The lookup order is `-data DIR`, `WARCRAFT_III_PATH`, then `../Data` relative to the executable directory. Keep the archive directory separate from `Project/Data`.

Pass `-project DIR` or the full path to `StarCraft-1.5.sc15` to either program to choose another copy. Default discovery tries `../Project` beside the bin directory, then the repository's `games/starcraft-1.5/Project` relative to `build/bin`. Custom build directories may need an explicit path. In the editor, F2 opens the browser and F5 refreshes its index. Escape returns to map editing. F5 on the map starts the companion executable. Ctrl+L toggles the low-load preset for test matches.

```sh
p=games/starcraft-1.5/Project
build/bin/starcraft15-editor -project "$p" --list
build/bin/starcraft15 -project "$p" --check
build/bin/starcraft15 -project "$p" --lookup Maps/Editor/Crosswind.w3x
build/bin/starcraft15-editor -project "$p" -map Crosswind -tft
build/bin/starcraft15 -project "$p" +map Maps/Editor/Crosswind.w3x
```

## Ownership and compatibility

- `project.c` reads the version 1 manifest. Supply one `format=1` and one `entry=Crosswind.w3x` line. The stem accepts 1–31 ASCII letters, digits, underscores or hyphens. The entry must exist in `Maps/Editor` with matching case, native terrain and map metadata. A .w3m selects classic data and a .w3x selects expansion data.
- The in-memory registry sorts project-relative paths under Assets, Data, Maps and Scripts. Lookups ignore ASCII case and return disk spelling. Dotfiles and .tmp files are excluded. Links, case collisions and truncated paths fail validation. Paths use forward slashes and must fit the engine's 255-byte name limit. A failed refresh preserves the previous snapshot. Successful refresh invalidates old item pointers.
- The standalone build sets `BZ_GAME` to `starcraft-1.5` and seeds its own defaults from the existing WC3 share tree. After argument and config parsing, `Project_Startup` resolves the chosen map and mounts the project as a loose directory before the installation. Archive priority remains unchanged. Only the project executable enables this hook. No network messages, map serialization or save formats changed.
- The editor keeps the art and import catalog on the installation path. Native saves, imported copies, external-change checks and reopening use the project path. The editor passes the selected project, edition, map and archive path to the sibling executable. The regular WC3 editor retains its original folder and executable.
- The registry indexes content. Referencing rules, unit types and scripts from the simulation is future gameplay work. Put editable originals in Source and export the runtime files separately. See the [folder guide](../../../games/starcraft-1.5/Project/README.md).

## Regression tests

```sh
make test-sc15
SC15_TEST_DATA="$WARCRAFT_III_PATH" make test-sc15
make test
```

The first command needs no installation. The optional Linux integration test needs a working OpenGL display or SDL's offscreen driver and a writable temporary directory. It starts the default map on a dedicated server, then exercises the editor's F5 path with a different map and edition, a stale installation map and a project path containing spaces. It checks server and client startup, screenshot output and isolation of the archive folder. The repo-wide suite exercises the original targets separately.
