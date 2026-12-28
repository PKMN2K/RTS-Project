# Luke Skywalker · Portrait V3.7

The camera stays fixed on Luke as he looks around and speaks. A recessed viewport frames the twin suns of Tatooine. Each ZIP opens independently with the project password.

| Download | Contents |
| --- | --- |
| [Fixed-camera preview](https://raw.githubusercontent.com/PKMN2K/RTS-Project/starcraft-star-wars/StarCraft-Star-Wars/WIP-Assets/Luke-v3.7/Luke-Portrait-Preview-v3.7.zip) | 13-second MP4 with four chapters, plus two PNG stills |
| [SC2 portrait](https://raw.githubusercontent.com/PKMN2K/RTS-Project/starcraft-star-wars/StarCraft-Star-Wars/WIP-Assets/Luke-v3.7/Luke-Portrait-M3-v3.7.zip) | M3 with nine texture maps and an optional static DDS |
| [Blender source](https://raw.githubusercontent.com/PKMN2K/RTS-Project/starcraft-star-wars/StarCraft-Star-Wars/WIP-Assets/Luke-v3.7/Luke-Portrait-Blender-v3.7.zip) | Packed Blender 4.3 file and M3 export helper |

## Installation

Import the Assets folder with its paths intact. Set the portrait model to `Assets/Units/FBLuke/FBLuke_TCW37Portrait.m3` and use the embedded `CameraPortrait`. The optional static fallback is `Assets/Textures/FBLuke_TCW37Portrait_Static.dds`. Keep the [V3.6 combat model](../Luke-v3.6/). Keep the portrait at its own scale.

## Framing and geometry

The camera holds the opening position, angle and 42.45° vertical field of view of the helmetless Colonel portrait throughout all four sequences. The close framing crops the crown slightly at 152 × 232. Luke and the reference each have 6,110 triangles. Luke uses 5,806 for the character and 304 for the cabin.

The offline preview plays Stand, Stand 01, Talk and Talk 01 once each at 30 fps. The clips start at 0, 4.67, 8 and 10 seconds. The M3 was reimported and checked for camera drift across all 390 frames. Final lighting still needs an in-game check.
