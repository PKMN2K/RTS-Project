# StarCraft 1.5 Terran models

Each folder holds one independent WinZip AES-256 archive. Choose a group and keep all its numbered parts together. Each group includes the matching textures, portrait art, model data and editable Blender sources. Shared files have identical contents across groups.

| Group | Contents | Parts | MiB |
| --- | --- | ---: | ---: |
| [Infantry](Infantry/) | Marine, Medic, Firebat v4 and Ghost | 11 | 65.0 |
| [Ground-Vehicles](Ground-Vehicles/) | SCV, Vulture, Spider Mine, Goliath v5.1 and Siege Tank | 11 | 64.0 |
| [Aircraft](Aircraft/) | Wraith, Dropship, Valkyrie, Science Vessel and Battlecruiser | 12 | 66.8 |
| [Heroes-Infantry](Heroes-Infantry/) | Sarah Kerrigan, Samir Duran and Alexi Stukov | 24 | 140.7 |
| [Heroes-Vehicles](Heroes-Vehicles/) | Three Jim Raynor skins and four Edmund Duke exports | 18 | 106.4 |
| [Buildings](Buildings/) | Ten buildings, six add-ons, fixed skins and the Adjutant | 9 | 53.8 |

## Get the files

For a fresh checkout of just the model packages, run the following commands.

```sh
git clone --branch starcraft-1.5 --single-branch --depth 1 --filter=blob:none --no-checkout https://github.com/PKMN2K/RTS-Project.git terran-models
cd terran-models
git sparse-checkout init --no-cone
git sparse-checkout set --no-cone "/games/starcraft-1.5/Project/Source/Models/Terran/"
git checkout
cd games/starcraft-1.5/Project/Source/Models/Terran
```

## Open a group

1. Check that the parts start at `.001` and end at the count in the table, without gaps. [SHA256SUMS](SHA256SUMS) gives the hash of each part.
2. In 7-Zip, open the first part, such as `Infantry/Terran-Infantry.zip.001`. If the split-file view shows one ZIP, open that ZIP. Enter the usual project password when prompted.
3. Extract outside the public checkout. Read `Terran/<group>/README.md` in the extracted folder. Merge the selected `Project` folders into a private copy of the [project](../../../README.md). Keep file names, case and relative paths intact.

### Join all six ZIPs on Linux or in Git Bash

Run this from the Terran directory. It verifies every part, writes the joined archives into a new folder in your home directory and checks the results against [ZIP-SHA256SUMS](ZIP-SHA256SUMS). Open the joined ZIPs with an AES-capable extractor.

```sh
(
  set -eu
  sha256sum -c SHA256SUMS
  out=$(mktemp -d "$HOME/SC15-Terran.XXXXXX")
  while read -r digest file; do
    group=${file#Terran-}
    group=${group%.zip}
    cat "$group/$file".[0-9][0-9][0-9] > "$out/$file"
  done < ZIP-SHA256SUMS
  (cd "$out" && sha256sum -c -) < ZIP-SHA256SUMS
  echo "$out"
)
```

## Import notes

- The 38 unit and skin exports include their portraits. Use the same MDX for both views. The Adjutant is a separate building portrait.
- Use the 16 team-colour models for building damage. The 16 optional fixed-colour alternatives lack the damage sockets. The building package includes the controller, effects and docking data.
- The hero packages include the supplied ability data, scripts, icons and effects for Psionic Lash, Frag Salvo and Fire for Effect. Review object IDs before merging templates into a map.
- The registry skips `Source`. Extracting the files leaves the startup map and balance settings unchanged. Keep the unpacked assets and password private.
