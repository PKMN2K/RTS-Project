# Warcraft III 1.31.1.12164 source archive

This folder contains the original CASC installation in an AES-256 encrypted ZIP. It includes 444 files and excludes the CD key and key changer. The source ZIP and the converted OpenRealm data pack are separate downloads.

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

Keep the six converted MPQs together. Two removable script overlays handle unsupported 1.31 constant initializers and skirmish town hall counting. Custom maps that use those constants may need additional engine support. The original source ZIP is unchanged by the conversion.

From the repository root, replace the example data path with the directory containing the converted MPQs.

```sh
build/bin/openwarcraft3 -data "/path/to/Warcraft-III-MPQ" -roc +map "Maps/Campaign/Human01.w3m"
build/bin/openwarcraft3 -data "/path/to/Warcraft-III-MPQ" -tft +map "Maps/FrozenThrone/Campaign/NightElfX01.w3x"
```

Omit `+map` and its argument for the main menu. The skirmish checks used `Maps/(2)BootyBay.w3m` and `Maps/FrozenThrone/(2)EchoIsles.w3x`. For offscreen captures, use `+camera edge 0` to keep the pointer from scrolling into fog. Remaining limitations include missing settings controls, some audio and rendering warnings, and the unimplemented `CripplePlayer` function when a player actually loses their base. The tests covered startup and short simulations. Full campaigns remain unverified.
