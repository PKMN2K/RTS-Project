# StarCraft: Star Wars asset guide

[Project downloads](../../../StarCraft-Star-Wars/README.md)

## Layout and privacy

Keep runtime exports in `StarCraft-Star-Wars/Assets/` and working files and previews in `StarCraft-Star-Wars/WIP-Assets/`. ZIP archives use WinZip AES-256. Store the password separately. Archive and member names can be visible. The Git ignore rules exclude loose working files. Verify the staged paths and encryption before each publication.

Verify the downloaded archive against the corresponding row of `SHA256SUMS`. For example, from the project directory, run `sha256sum Assets/AWing-SC2.zip`. Test extraction with `7z t Assets/AWing-SC2.zip` and enter the password at the prompt. Extract into a local directory outside the repository.

## Using the A-wing

Import the model and textures together with their original paths. The unit model lives at `Assets/Units/AWing/AWing_TCW.m3` within the extracted game archive. All seven texture references resolve under `Assets/Textures/`. Match the actor scale of the T-65 v2. The airframe measures 0.948725 game units along Y, or 51.49% of the T-65's length.

The v2 model has 2,362 triangles, 53 bones, 12 sockets and 17 sequences at 30 fps. It faces negative Y with Z up. Remove the previous ventral weapon and any actor references to the old combined shield and boost clips.

| State | Normal | Shields up | High burn |
| --- | --- | --- | --- |
| Hover | `Stand` | `Stand Superior` | `Stand Alternate` |
| Flight | `Walk` | `Walk Superior` | `Walk Alternate` |
| Stationary burst | `Attack` | `Attack Superior` | Locked |
| Moving fire | `Walk Attack` | `Walk Attack Superior` | Locked |
| Deflector | `Spell` | `Spell Superior` | Locked |
| Breakup | `Death` | `Death Superior` | `Death Alternate` |

Preserve the frame when switching between flight and moving fire. Both clips have a four-second loop. Alternate the right and left cannon sockets on frames 4, 9, 14 and 19 of each 30-frame volley. The game archive lists every firing frame.

When high burn starts, drop the shield and stop firing. Play `Spell Start` once, loop `Walk Alternate` or `Stand Alternate`, then play `Spell End` once. Resume unshielded flight or hover. Keep both weapons and shields disabled in the game data through the entire boost and cutoff. The M3 supplies the animation choices. The viewer enforces the same restrictions.

Set movement speed, damage, projectiles, shield strength and sound in the game data. The project stores assets independently of any running game or map. Blender M3 round-trip checks cover the exported geometry, animation samples and loop boundaries. In-game playback still requires a separate test.

## Editing

Open the source in Blender 4.3.2. Run `Select-Flight.py` in the Text Editor with Alt+P to try each sequence. Use Rendered shading for light effects. For a fresh export, enable [PKMN2K m3addon](https://github.com/PKMN2K/m3addon) 0.6.0 and run `Export-AWing.py`. It saves a numbered M3 next to the source. Keep a single UV map, the `m3sign` face attribute, the rig and the material names. Rebuild edited DDS maps separately with mipmaps and the same paths. The game normal map stores X in alpha and Y in green.
