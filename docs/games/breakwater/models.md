# Model Bay

For map-specific changes, open the [Model and Texture Manager](manager.md) with **F7** or use the [Object Editor](objects.md#add-an-m3). Its imports embed the original M3 and supported DDS files in your map. F2 affects only types that follow the local profile. The four shipped model slots remain available.

![Kestrel preview in the Model Bay](model-bay.jpg)

## Try a change in one minute

1. Press **F2** or open **Models** from the top bar. The match pauses. Pick **Kestrel** to work on the aircraft. Skiff, Breaker and Core have their own slots.
2. The included 904-triangle ship appears in the preview. Drag the preview to rotate it. Use the arrows to inspect the available clips and the Blue and Red buttons to check the team masks.
3. Adjust model scale or turn the forward direction in 90° steps. Click **Apply**. The existing units and production portraits update immediately. New units of that type use the same choice.
4. To undo the change, select the same type and click **Restore default**, then **Apply**. Escape or Close discards a pending edit.

The Kestrel slot always flies. Its model can be changed while the match is paused. Press **3** to select aircraft when you return to play and **W** to train one.

**Try Kestrel** in a different slot previews the ship as a cosmetic replacement. A Skiff with this appearance still drives on the ground and captures the relay. Existing saved choices continue to work. To distinguish a previously reskinned Skiff from an aircraft, restore the Skiff default.

## Import your own model

Keep a community-authored MD34 `.m3` model and its referenced DDS files in one folder. Use **Open M3 file** or drop the M3 on the window. The loader matches texture basenames without regard to case. For example, a reference to `Assets\Textures\Scout_Diffuse.dds` reads `Scout_Diffuse.dds` beside the chosen model. Give the files distinct names. No archive, project import, model conversion or editor installation is required.

Use [the four example models](../../../games/breakwater/models) as starting points. Work on copies in a separate folder so you can always return to the defaults. The game saves local file paths, scale and facing in `user://breakwater-models.json`. It never modifies the model or textures. Keep the custom folder in place. Reopen an edited file to refresh the preview. A missing saved model is reported and the original appearance is restored on startup.

## Supported subset

| Data | Current behavior |
| --- | --- |
| Model | MD34 section directory, MODL versions 20, 21, 23, 25, 26, 28, 29 and 30. Uses the first mesh division and standard batches. |
| Geometry | Indexed triangles, region-relative indices, packed normals and tangents, optional vertex tint, first UV set. Reads the common one-to-four-UV vertex strides. |
| Materials | Standard MAT_ versions 15–20. Primary diffuse, emissive, specular intensity and tangent normal maps. Opaque material diffuse alpha blends team paint with the base texture. |
| Textures | Classic 2D DDS with DXT1, DXT3, DXT5, ATI2/BC5U or uncompressed RGBA8/BGRA8 pixels. Uses the top mip. Normal maps use alpha/green for DXT5 and red/green for BC5. |
| Rig | Up to four weighted bone influences per vertex, local bone palettes, parent-first skeletons and inverse bind matrices. |
| Animation | Named SEQS clips with STG_/STC_ translation, quaternion and scale keys. Playback uses Stand, Walk, Attack, moving attack and Spell clips or the map’s explicit bindings. Preview can cycle through other named clips. |
| Limits per model | 32 MiB M3 input, 120,000 submitted vertices, 240,000 triangles, 128 surfaces, 256 bones, 256 clips and 200,000 imported transform keys. DDS sides up to 4096, 48 MiB per input and 64 MiB total top-level texture payload. |

Treat this as an initial interoperability subset. MD33, separate M3A animations, DX10 DDS headers, composite or transparent material stacks, material animations, complex blending, particles, ribbons, cloth, cameras, collision shapes, sound events, attachments and other special effects are outside this implementation. A model may display its mesh while omitting those features. The game does not write M3 files.

## Runtime and verification

- [catalog.gd](../../../games/breakwater/godot/catalog.gd) opens the loose `models/` directory next to the executable. In source builds it uses `games/breakwater/models/`. Missing required files stop startup with a diagnostic. Use the [export targets](README.md#test-and-export) so all assets travel with the program.
- [m3.gd](../../../games/breakwater/godot/m3.gd) validates section tags, versions, extents and local indices. Each reference has a count, section index and flags. Each 16-byte directory entry has a reversed tag, offset, element count and version. Positions are transformed from source coordinates to Godot as (-y, z, -x). Apply the same basis to inverse binds and animated rotations. The renderer uses clockwise triangles.
- [dds.gd](../../../games/breakwater/godot/dds.gd) feeds compressed blocks directly to Godot. [hull.gdshader](../../../games/breakwater/godot/hull.gdshader) combines the material maps. [model_actor.gd](../../../games/breakwater/godot/model_actor.gd) shares the mesh, textures, skin, clips and per-team materials across instances. Bone poses and playback clocks are independent. The preview viewport only renders while open.
- [model_bay.gd](../../../games/breakwater/godot/model_bay.gd) keeps changes in the preview until Apply. The live match keeps its simulation IDs and selection. There are no network or save format changes to OpenRealm.
- The example geometry and materials are original. The files were serialized and read back with the independent [SC2Mapster M3 add-on](https://github.com/SC2Mapster/m3addon/tree/58935005c4465a219a740f6b740253533eda773f). Its [schema](https://github.com/SC2Mapster/m3addon/blob/58935005c4465a219a740f6b740253533eda773f/structures.xml) and OpenRealm's [existing loader](../../../games/starcraft-2/renderer/m3/r_m3_load.c) are useful references. The game has no Python or Blender runtime dependency.

Run `make -f games/breakwater/Makefile check` from the repository root. The model test checks mesh counts, materials, a moving weapon bone, loop flags, DDS layouts and invalid input. The control test exercises preview, cancellation, invalid drops, team materials, selection, persistence, restoration and restart. Inspect `build/breakwater/models.log` or `controls.log` if a check fails. The default examples exercise MODL 23. Additional local fixtures with versions 20, 26 and 30 cover different layouts. Compatibility with arbitrary third-party packs still needs asset-by-asset verification.

[Back to the skirmish guide](README.md)
