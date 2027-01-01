# StarCraft 1.5 battle interfaces

This folder holds the Terran, Protoss and Zerg battle interfaces and shared animated cursors. The eight numbered files form one **WinZip AES-256** archive. Use the usual project password and keep the extracted files in a private working copy. The game and editor skip the `Source` folder.

## Get the package

If you already have all eight parts, skip the download. To fetch only this directory from a new checkout, run the following commands.

```sh
git clone --branch starcraft-1.5 --single-branch --depth 1 --filter=blob:none --sparse https://github.com/PKMN2K/RTS-Project.git sc15-ui
cd sc15-ui
git sparse-checkout set games/starcraft-1.5/Project/Source/UI
cd games/starcraft-1.5/Project/Source/UI
```

Keep `.001` through `.008` together. [SHA256SUMS](SHA256SUMS) lists each part and the complete ZIP. Use a new output folder outside the repository.

**Windows Command Prompt**

```bat
mkdir "%USERPROFILE%\SC15-UI"
copy /b /-y StarCraft-1.5-Battle-UI.zip.00? "%USERPROFILE%\SC15-UI\StarCraft-1.5-Battle-UI.zip"
certutil -hashfile "%USERPROFILE%\SC15-UI\StarCraft-1.5-Battle-UI.zip" SHA256
```

**Linux**

```sh
mkdir -p "$HOME/SC15-UI"
head -n 8 SHA256SUMS | sha256sum -c - &&
  cat StarCraft-1.5-Battle-UI.zip.00[1-8] > "$HOME/SC15-UI/StarCraft-1.5-Battle-UI.zip"
sha256sum "$HOME/SC15-UI/StarCraft-1.5-Battle-UI.zip"
```

The joined ZIP is 45,734,877 bytes. Its SHA-256 should be `b266433b162d7b3324fdbf70889735cbfd53f5ceecc6ecc916d7cdc8345d82c9`. Open it with an AES-capable extractor such as 7-Zip and enter the password at the prompt.

## Play and edit

1. Read `START-HERE.txt` inside the archive. Copy `BattleUI` and the launchers next to the existing Phase 1 play launcher. Leave each `Interface.mpq` inside its own faction folder.
2. On Windows, run `Play-Terran.cmd`, `Play-Protoss.cmd` or `Play-Zerg.cmd`. On Linux, run `sh Battle-UI.sh Terran`, substituting `Protoss` or `Zerg` as desired. The choice affects presentation for that session. Launch the original game to return to the default interface.
3. For editing, merge the exported UI files into a private copy of the [project](../../README.md). Keep the existing manifest and startup map. The archive includes its own internal checksums.

| Path in the archive | Contents |
| --- | --- |
| `BattleUI` | Three runtime overlays for the native command grid, minimap, portrait, inventory, resource strip and tooltips |
| `Project/Assets/UI` | HUD textures, cursor model and atlas, command icons and supplemental selection artwork |
| `Project/Data/UI` | Faction skin definitions, console layout, animation timings and frame index |
| `Project/Source/UI` | Editable Blender Grease Pencil master, export tools and rebuild instructions |
| `Review` | Standalone footage, full-resolution stills, cursor sheets and test notes |

The overlays preserve existing game rules and use the native twelve command slots. A map with its own interface overrides may need a skin merge. The supplemental wireframes are editor assets. Linux captures cover 4:3 and 16:9. Windows execution has not been tested.
