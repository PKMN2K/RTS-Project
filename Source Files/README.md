# Warcraft III 1.31.1.12164 source archive

The installation ZIP contains 444 files from the original Warcraft III CASC installation. The two remaining files are in a separate AES-256 encrypted supplement. The converted OpenRealm data pack is a separate download.

## Optional source supplement

Keep [`Warcraft-III-v1.31-Supplement.zip`](Warcraft-III-v1.31-Supplement.zip) with the source ZIP to preserve all 446 original files. The supplement uses the project password and restores the original folder paths. OpenRealm does not require it for play. Keep the extracted files private and outside the checkout.

The supplement is 996,454 bytes. Its SHA-256 checksum is `42335c99a128e0951802bee34a28a2cbfd55ca83f541fe69f3d8d7d69c8da9c3`.

## Reassemble the converted MPQs

For standalone play, keep `Warcraft-III-MPQ.zip.001` through `.252`, `MPQSUMS` and `join_mpq.py` in this folder. Run `python3 join_mpq.py` or `py -3 join_mpq.py` on Windows. The script verifies every part and the complete ZIP. Leave 3.6 GB free for assembly and extraction.

| Joined ZIP | Value |
| --- | --- |
| Name | `Warcraft-III-MPQ.zip` |
| Size in bytes | 1,579,638,780 |
| SHA-256 | `bbc362c6b4d4f83e7a12f1f9f959d2a5bb643f8a08fa246515d5a6157160b197` |

Extract the archive with an AES-compatible utility and enter the project password locally. Use the extracted `Warcraft-III-MPQ` folder for both editions. The four larger download parts and the 252 GitHub parts form the same ZIP. Keep each set separate.

## Reassemble the source ZIP

Check out the `warcraft-3-standalone` branch. Keep all 320 numbered parts, `SHA256SUMS` and `join_source.py` together. From this folder run the following command with Python 3.8 or later.

```console
python3 join_source.py
```

On Windows, use `py -3 join_source.py`. The script checks each part and the joined ZIP before saving it. Allow 2.1 GB of free space for the ZIP. Extract it with an AES-compatible archive utility and enter the password locally. Keep the password out of commits and logs.

| Joined ZIP | Value |
| --- | --- |
| Name | `Warcraft-III-v1.31.zip` |
| Size in bytes | 2,011,413,036 |
| SHA-256 | `399b20865d1f23308d5a0b228dd94b9c48984aa81c533e4286d6e5b2316d1423` |

## OpenRealm compatibility

The Warcraft III loader at `8291f01` expects MPQs. Directly pointing it at the CASC directory produced black menus and missing maps. The separate English MPQ conversion used CascLib `52f2edc` and the OpenRealm MPQ writer in storage mode to avoid compressed-sector readback errors. It includes shared assets, English localization, expansion campaigns, balance tables, 18 nested tilesets and texture aliases. The map terrain and info files were readable in all 300 converted maps.

The current branch runs the original 1.31 scripts. For a new game, use a data directory containing `War3.mpq`, `War3Local.mpq`, `War3Patch.mpq` and `War3x.mpq`. Keep `Z-131-compat.mpq` and `Z-BaseCounts.mpq` outside that directory to use native constants and upgrade counting. The overlays are included for older builds and the extracted six-file configuration still works for the maps tested. The archived MPQ README describes the older build.

Native saves now use version 156 and browser saves use version 16. Older saves are incompatible. The [melee visibility notes](../docs/games/warcraft-3/fog-and-cinematics.md#melee-exposure) describe the new exposure and recovery behavior.

From the repository root, replace the example data path with the directory containing the converted MPQs.

```sh
build/bin/openwarcraft3 -data "/path/to/Warcraft-III-MPQ" -roc +map "Maps/Campaign/Human01.w3m"
build/bin/openwarcraft3 -data "/path/to/Warcraft-III-MPQ" -tft +map "Maps/FrozenThrone/Campaign/NightElfX01.w3x"
```

Omit `+map` and its argument for the main menu. The skirmish checks used `Maps/(2)BootyBay.w3m` and `Maps/FrozenThrone/(2)EchoIsles.w3x`. For offscreen captures, use `+camera edge 0` to keep the pointer from scrolling into fog. Linux headless checks used a 3,100-frame limit on each of these four maps, both with the six-file package and with the four core MPQs. Five video settings controls still lack FDF bindings. Audio, rendering and full campaign completion remain unverified.
