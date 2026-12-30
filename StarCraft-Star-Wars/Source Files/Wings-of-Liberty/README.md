# StarCraft II – Wings of Liberty (USA)

The 600 numbered files form **one AES-256 encrypted ZIP**. It contains the original 7-Zip archive, which holds one disc image. The project password is shared separately.

## Download all parts

Run these commands with Git installed. The sparse checkout selects this archive and the files in its parent folders.

```sh
git clone --depth=1 --single-branch --branch starcraft-star-wars --filter=blob:none --sparse https://github.com/PKMN2K/RTS-Project.git sc2-disc
cd sc2-disc
git sparse-checkout set "StarCraft-Star-Wars/Source Files/Wings-of-Liberty"
cd "StarCraft-Star-Wars/Source Files/Wings-of-Liberty"
```

## Extract

1. Keep `Wings-of-Liberty.zip.001` through `Wings-of-Liberty.zip.600` together in the same folder.
2. Open `Wings-of-Liberty.zip.001` in 7-Zip, choose **Extract** and enter the project password. 7-Zip reads all 600 parts in order.
3. Open the recovered `.7z` to extract the ISO if needed. Allow about 31 GB of free space for the Git clone, checked-out parts, extracted archive and disc image.

## Verify

Run `sha256sum -c SHA256SUMS` from this folder in Git Bash or Linux to check every part.

| File | Bytes | Checksum |
| --- | ---: | --- |
| Encrypted ZIP, all parts concatenated in order | 7,494,728,627 | SHA-256 `6b63f49a9f1485932ba57eb6e3503ed76cc9f4d728cf881a8a22923ba7adb953` |
| StarCraft-II-Wings-of-Liberty-USA.7z | 7,494,728,255 | SHA-1 `c0203e79c062e34e93ef61293074e89cce9bdf91` |
| StarCraft II - Wings of Liberty (USA).iso | 7,506,198,528 | CRC32 `9382A83E` |
