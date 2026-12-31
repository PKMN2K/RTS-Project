# StarCraft 1.5 terrain archive

This directory holds one WinZip AES-256 encrypted ZIP in 143 numbered parts. It covers Badlands, Space Platform, Installation, Ashworld, Jungle, Desert, Ice and Twilight. Use the existing project archive password when extracting. Keep the password and extracted content private.

## Download only this directory

Skip this step if you already have the branch and all parts. For a new checkout, these commands fetch the terrain folder without the large installation archives.

```sh
git clone --branch starcraft-1.5 --single-branch --depth 1 --filter=blob:none --sparse https://github.com/PKMN2K/RTS-Project.git terrain-download
cd terrain-download
git sparse-checkout set games/starcraft-1.5/Project/Source/Terrain
cd games/starcraft-1.5/Project/Source/Terrain
```

## Reassemble and extract

1. Keep the parts from `.001` through `.143`, [SHA256SUMS](SHA256SUMS) and [join.py](join.py) together. From this folder run `python3 join.py ~/SC15-private` on Linux or `py -3 join.py "%USERPROFILE%\SC15-private"` in Windows Command Prompt. The script verifies each part and the joined archive. It leaves the encrypted ZIP in the chosen output directory and refuses to overwrite an existing file.
2. Open `StarCraft-1.5-Terrain.zip` with an AES-capable extractor such as 7-Zip. Enter the project password at the extraction prompt. Allow about 2.5 GiB of free space for assembly and extraction, in addition to the parts.
3. Read `START-HERE.md` inside the ZIP. The enclosed `Project` folder can be merged into a **private copy** of the [project](../../README.md). Keep the existing manifest and startup map. The loose files will appear in the project browser after refresh. The replay kit has its own launcher and data.

The joined file is 895,070,108 bytes. Its SHA-256 is `0db7fa5eaa17c30c3c5139a3a4209e5ed6332e37fdfef257446df87782865074`.

## Contents

| Location inside the ZIP | Purpose |
| --- | --- |
| `Project/Assets/Terrain` | 86 original BLP ground brushes and 1,040 revised exports including 176 MDX pieces and 768 water and lava frames |
| `Project/Data/Terrain` | Brush import destinations, per-map runtime paths and file checksums |
| `Project/Maps/Tests/Terrain` | 16 regular maps, 16 closed controls, eight two-ramp maps and one bypass test |
| `Project/Source` | Two Grease Pencil masters, 86 matching ground PNGs and reference images |
| `Verification` | Self-contained Linux x64 ramp retest kit, movement patch and results |
| `Reference` | Earlier cliff and liquid release, original palette maps and authoring tools |

Use the revised exports for the retested appearance. The Blender masters and early reference files predate those changes. The two liquid styles occupy the same runtime definition, so use one variant per map. The small test tables are scoped to the supplied terrain packs. Keep them separate from the installation data.

The archive is excluded from the runtime registry by its location in `Source`. This delivery leaves gameplay code, the startup map and the [desktop project format](../../../../../docs/games/starcraft-1.5/README.md) unchanged.
