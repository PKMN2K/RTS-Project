# StarCraft 1.5 terrain archive

This directory holds one WinZip AES-256 encrypted ZIP in 184 numbered parts. It covers Badlands, Space Platform, Installation, Ashworld, Jungle, Desert, Ice and Twilight. Use the existing project archive password when extracting. Keep the password and extracted content private.

## Download only this directory

Skip this step if you already have the branch and all parts. For a new checkout, these commands fetch the terrain folder without the large installation archives.

```sh
git clone --branch starcraft-1.5 --single-branch --depth 1 --filter=blob:none --sparse https://github.com/PKMN2K/RTS-Project.git terrain-download
cd terrain-download
git sparse-checkout set games/starcraft-1.5/Project/Source/Terrain
cd games/starcraft-1.5/Project/Source/Terrain
```

## Reassemble and extract

1. Keep the parts from `.001` through `.184`, [SHA256SUMS](SHA256SUMS) and [join.py](join.py) together. From this folder run `python3 join.py ~/SC15-private` on Linux or `py -3 join.py "%USERPROFILE%\SC15-private"` in Windows Command Prompt. The script verifies each part and the joined archive. It leaves the encrypted ZIP in the chosen output directory and refuses to overwrite an existing file.
2. Open `StarCraft-1.5-Terrain.zip` with an AES-capable extractor such as 7-Zip. Enter the project password at the extraction prompt. Allow about 3 GiB of free space for assembly and extraction, in addition to the parts.
3. Read `START-HERE.md` inside the ZIP. The enclosed `Project` folder can be merged into a **private copy** of the [project](../../README.md). Keep the existing manifest and startup map. The loose files will appear in the project browser after refresh. The replay kit has its own launcher and data.

The joined file is 1,154,279,895 bytes. Its SHA-256 is `a827643d9ab26b52e9ad5b3b513efe5340ec44d506c9b4f86fdd4b585a5d32e5`.

## Try the terrain transitions

After extracting, open `Verification/Transitions/Comparisons` for 24 original and revised in-game views. The Linux x86-64 player uses SDL2 and OpenGL. Close each scene before starting the next one.

```sh
cd Verification/Transitions
sh Replay/Run-Linux.sh 01 ground
sh Replay/Run-Linux.sh 01
sh Replay/Run-Linux.sh 12
sh Editor/Preview.sh ice
```

These commands show Badlands ground materials, the Badlands water ramp, the Desert lava ramp and the Ice editor palette. If the extractor removed permissions, run `chmod +x Replay/Linux/bin/starcraft15 Editor/bin/starcraft15-editor` in the same directory.

## Contents

| Location inside the ZIP | Purpose |
| --- | --- |
| `Project/Assets/Terrain` | 86 brush atlases and 1,064 runtime files including the darker ground, ramp treads, bank textures, 176 meshes and 768 animation frames |
| `Project/Data/Terrain` | Brush destinations, per-map asset paths, checksums and scene mappings |
| `Project/Maps/Tests/Terrain` | Eight flat studies plus the 41 original routing maps |
| `Project/Source` | Two Grease Pencil masters, 86 source PNGs, reference images and the transition tools |
| `Verification/Transitions` | Current player, editor, eight editable studies, comparison captures and verification summaries |
| `Verification` | Original Linux ramp test kit, movement patch and results for comparison |
| `Reference` | Earlier cliff and liquid release, original palette maps and authoring tools |

Use the current exports for terrain work. The Blender masters and earlier reference files predate the terrain revisions. Select a single water or lava variant per map. Keep the test data packs separate from installation archives.

The [renderer and editor notes](../../../../../docs/games/starcraft-1.5/README.md#terrain-transitions) explain how to enable ground blending and select the matching landing and bank assets. The registry excludes this archive under `Source`. The project manifest, startup map, movement rules and pathing grids stay unchanged.
