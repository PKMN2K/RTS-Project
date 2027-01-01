# StarCraft and Brood War source archives

Each folder contains one AES-256 encrypted ZIP split into numbered parts. The six archives can be downloaded and opened independently. These are the original data, music and movie packages. The project keeps them under `Source` so the editor and player skip them.

| Archive | Parts | Joined bytes | Files |
| --- | ---: | ---: | ---: |
| [StarCraft-Data.zip](StarCraft/Data/) | 52 | 284,549,078 | 3,839 |
| [StarCraft-Music.zip](StarCraft/Music/) | 48 | 264,234,170 | 20 |
| [StarCraft-Movies.zip](StarCraft/Movies/) | 67 | 363,382,711 | 27 |
| [BroodWar-Data.zip](BroodWar/Data/) | 58 | 314,604,988 | 2,543 |
| [BroodWar-Music.zip](BroodWar/Music/) | 62 | 340,015,196 | 21 |
| [BroodWar-Movies.zip](BroodWar/Movies/) | 54 | 295,574,922 | 7 |

## Download a single archive

For example, to fetch StarCraft data from a new checkout, run the following commands. Substitute another folder from the table as needed.

```sh
git clone --filter=blob:none --sparse --depth 1 --single-branch --branch starcraft-1.5 https://github.com/PKMN2K/RTS-Project.git sc15-classic
cd sc15-classic
git sparse-checkout set games/starcraft-1.5/Project/Source/Classic/StarCraft/Data
```

To fetch all six, use `git sparse-checkout set games/starcraft-1.5/Project/Source/Classic` for the last command.

## Verify and open

1. Keep the parts for one archive together in a folder, beginning with `.001`. Each part except the last contains 5,505,024 bytes.
2. In that folder, run `sha256sum -c SHA256SUMS` in Git Bash or Linux to check the parts.
3. Open the `.001` file in 7-Zip and extract to a private folder outside the checkout. If the first extraction produces a ZIP, open that ZIP too. Enter the project password at the prompt.
4. To check a joined ZIP, compare its SHA-256 with the [complete archive checksums](SHA256SUMS). The joined ZIPs preserve the original bytes.

Keep passwords and extracted files out of the repository.
