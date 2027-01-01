# Star Wars – Empire at War Gold Pack (USA)

The 471 numbered files form one AES-256 encrypted ZIP. It contains the original `Star Wars - Empire at War - Gold Pack (USA).7z`.

## Download all parts with Git

For a fresh download, run these commands from the parent folder where you want to create `eaw-source`. Git retrieves this folder and the files along its path.

```sh
git clone --depth 1 --filter=blob:none --sparse --branch star-wars-wc3 https://github.com/PKMN2K/RTS-Project.git eaw-source
git -C eaw-source sparse-checkout set "games/star-wars/Project/Source/source file"
```

The files are in `eaw-source/games/star-wars/Project/Source/source file`. If you already have all 471 parts, skip this download.

## Extract the 7z

1. Keep every part from `.001` through `.471` in the same folder with its original name.
2. Open `Star-Wars-Empire-at-War-Gold-Pack-USA.zip.001` in 7-Zip and select **Extract**. Enter the project password when prompted.
3. Save the 7z outside the checkout. Allow at least 3 GB of free space for it.

## Verify the files

`SHA256SUMS` lists each part's checksum. On Windows, run the following PowerShell command in the folder containing the extracted 7z and compare the result with the original SHA-256 below.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath 'Star Wars - Empire at War - Gold Pack (USA).7z'
```

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| Original 7z | 2,960,274,212 | `78de233dd95f12a59219225e99245310f836a3ccbc46ab830a24ba044626ec6b` |
| Joined ZIP | 2,960,274,488 | `87f1b50c738c83500c82612683d80f1cb4f1340dd9480ddce58cbfbd237fd8c2` |
