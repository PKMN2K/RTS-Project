# X-wing pilot · Twi’lek cockpit portrait

The fixed camera frames the pilot between the canopy rails. The raised amber visor leaves her eyes and brows visible. Two striped lekku move with her head, with one draped over the flight harness.

Each download opens independently with the project password. Use an AES-256 compatible ZIP reader such as 7-Zip.

| Download | Contents |
| --- | --- |
| [SC2 portrait](https://raw.githubusercontent.com/PKMN2K/RTS-Project/starcraft-star-wars/StarCraft-Star-Wars/WIP-Assets/XWing-Pilot/XWing-Pilot-M3.zip) | Separate animated portrait M3, seven DDS maps and a static DDS fallback |
| [Blender source](https://raw.githubusercontent.com/PKMN2K/RTS-Project/starcraft-star-wars/StarCraft-Star-Wars/WIP-Assets/XWing-Pilot/XWing-Pilot-Blender.zip) | Blender 4.3.2 scene with packed textures, rig, four actions and export helper |
| [Preview](https://raw.githubusercontent.com/PKMN2K/RTS-Project/starcraft-star-wars/StarCraft-Star-Wars/WIP-Assets/XWing-Pilot/XWing-Pilot-Preview.zip) | 13-second silent MP4 with four chapters, plus full-size and 152 × 232 PNG stills |

## Installation

Import the M3 package’s `Assets` folder with the paths intact. Set the portrait to `Assets/Units/XWing/XWing_TCW_Portrait.m3` and select `CameraPortrait`. The optional static portrait is `Assets/Textures/XWing_TCW_Portrait_Static.dds`. Keep the existing X-wing flight model and its scale unchanged.

## Animation

| Sequence | Starts in preview | Frames at 30 fps | Movement |
| --- | --- | ---: | --- |
| Stand | 0.00 s | 140 | Breathing, eye movements and two blinks |
| Stand 01 | 4.67 s | 100 | Glance toward the cockpit instruments and return |
| Talk | 8.00 s | 60 | Short acknowledgment with a nod |
| Talk 01 | 10.00 s | 90 | Longer radio response with a head turn |

## Geometry and checks

The pilot uses 5,956 triangles and the cockpit uses 154. The exported and reimported model totals **6,110 triangles**, matching the [Luke portrait](../Luke-v3.7/). The rig has 46 bones including the camera and four light transforms.

The M3 was reimported using [PKMN2K’s M3 add-on](https://github.com/PKMN2K/m3addon/tree/4052bfd23416b100a8aba078a6cc6d7b934d9dd5). The camera stayed fixed across all 390 frames. The offline preview uses the exported meshes, DDS maps and reimported animation. Lighting and actor playback still need a check in StarCraft II.
