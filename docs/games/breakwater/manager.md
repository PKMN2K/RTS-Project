# Model and Texture Manager

![A Kestrel with the diffuse channel and linked types visible](model-manager.jpg)

Press **F7** to edit a map’s models or start **Model-Manager.cmd** on Windows or **./Model-Manager.sh** on Linux for a working copy of [Stormwatch](../../../games/breakwater/examples/Stormwatch.bwmap). In a source checkout, follow the [build instructions](README.md#build-from-source) and run `godot --path games/breakwater/godot -- --model-manager`.

[Watch a 17-second demonstration](model-manager.mp4)

## Give Halcyon its own appearance

1. In Stormwatch, select **Halcyon**. Halcyon and Kestrel initially share one model when the local profile is at its defaults. **This type** gives Halcyon an independent appearance when you change it. Choose **All linked** before editing if both should change. The names beneath these buttons identify the current group.
2. Click the copper swatch. Switch between Blue, Red and Neutral to see team colors under the new finish. Drag to orbit, scroll to zoom and click the percentage to reset the camera.
3. Choose **Restore** to recover the appearance from the start of this visit to F7. Drop [Copperwing.bwmodel](../../../games/breakwater/examples/Copperwing.bwmodel) onto the manager. The example uses the 624-triangle Sunwing airframe. Its embedded finish and clip bindings stay with the file.
4. Click **Animations**. The X and C slots use the model’s Attack clip. Choose another clip from the preview menu, press **Space** to pause and drag the slider to inspect a pose. Preview speed and camera controls affect only this window. The [preview pivot](../../../games/breakwater/godot/model_bay.gd) uses XYZ rotation order to spin the model before applying camera pitch, keeping the same viewing angle throughout a turn.
5. Press **F5** to test. **X** raises the shield and plays the selected animation. **C** pushes nearby enemies. Press **F7** to return. **Ctrl+S** saves the map.

![A portable Sunwing airframe with per-ability animation choices](model-actions.jpg)

## Inspect and replace a texture

On **Textures**, select Diffuse, Normal, Specular or Emissive. Each tile corresponds to a referenced DDS file. The menu lists every file, including additional materials. A single file can supply multiple channels. The preview shows the original pixels before the hull finish is applied. **Alpha** shows the fourth channel as grayscale. For opaque diffuse maps, black indicates team paint and white preserves the authored hull color.

**Inspect DDS** expands the layer. Gold circles mark mesh triangles that sample a single point in a palette. Mint lines show UV edges. Use **Fit UVs** for a close view of the referenced region, **Full DDS** for the full image, the wheel for zoom and drag for pan. **UVs** hides or shows the overlay. **Esc** returns to the 3D view.

![Kestrel diffuse palette magnified to show the pixels used by the hull](model-palette.jpg)

Click **Replace DDS** or drop a single DDS on the Textures panel. The manager rebinds the bytes to the existing reference, so the replacement filename can differ. The mesh UV coordinates stay the same. A malformed, missing or oversized file leaves the last valid model in place. Read the [supported M3 and DDS formats](models.md#supported-subset) before importing.

## Share a model

| Task | Control | What travels |
| --- | --- | --- |
| Use a model already in this map | Assigned model | A link to a stock or embedded model |
| Bring in a loose M3 | Import model or drop the .m3 | The MD34 mesh and referenced sibling DDS files |
| Reuse across open drafts | Copy and Paste, or Ctrl+C and Ctrl+V | The complete appearance, including local profile art if selected |
| Send an appearance to another mapper | Save model | A self-contained `.bwmodel` file with the model, textures, finish and clip bindings |
| Edit the original art externally | Source ZIP | The M3 and current DDS bytes with flat filenames. Extract the ZIP before importing the M3 |
| Share game statistics, scale, orientation and production | [Export type in F4](objects.md) | The complete `.bwobject` and its dependencies |

Only referenced embedded art counts toward the map’s 32 MiB limit. Several types pointing to the same bundle count once. Independently imported copies count separately. Changing the final reference removes the previous model from the next save. To keep a spare variant, use Save model first.

**F4** opens object properties, including scale and facing. **F6** opens [weapons and abilities](weapons.md). Switching panels keeps pending edits. **Apply to map** or **F7** commits the full transaction. **Ctrl+Z** in the map undoes it. **Cancel** discards pending edits across all three panels after confirmation. The [F2 Model Bay](models.md) retains its device-specific profile. Once a map embeds that model, subsequent F2 changes leave the embedded copy alone.

## Implementation and tests

- [model_manager.gd](../../../games/breakwater/godot/model_manager.gd) edits the same working copy as [object_editor.gd](../../../games/breakwater/godot/object_editor.gd). Shared scope follows actual resolved model identity through [catalog.gd](../../../games/breakwater/godot/catalog.gd). Editing a profile-backed appearance captures the model and folds the local facing and scale into that type. Explicit assignment keeps the destination type’s own scale and facing.
- [model_tools.gd](../../../games/breakwater/godot/model_tools.gd) builds a new bundle, checks it through the M3 reader, and validates the candidate roster before replacing any links. The original file and previous undo entries remain unchanged. The version 1 portable file has format `Breakwater model` and one `asset` using the [same encoding as maps and objects](../../../games/breakwater/godot/objects.gd). The optional presentation-only `setup` contains a finish index `paint` from 0 to 5 and a `routes` dictionary. Absence selects the original finish and automatic clips. Existing map v3 and object v2 containers are unchanged. Older readers ignore the optional appearance settings. Network, simulation and game saves are unchanged.
- [model_actor.gd](../../../games/breakwater/godot/model_actor.gd) resolves `Stand`, `Walk`, `Attack`, `Attack Walk`, `Z`, `X` and `C` once per action. Explicit routes refer to exact authored clips. Moving attacks fall back to Attack. Casts use the slot override or the first matching Spell clip after a successful command. Mapping an animation changes presentation only. The unit must still have a power in the corresponding slot or meet the normal firing rules. The manager does not create new skeletal tracks or bake finishes into the original DDS.
- [texture_view.gd](../../../games/breakwater/godot/texture_view.gd) uses the first UV set on surfaces referencing the selected texture. It shows one texture tile. The overlay caps unique edges at 40,000 for responsiveness. Fit uses all referenced vertices. [hull.gdshader](../../../games/breakwater/godot/hull.gdshader) applies the finish to non-team diffuse pixels.
- Run `make -f games/breakwater/Makefile check` at the repository root. [Material tests](../../../games/breakwater/tests/materials.gd) verify replacements, rejection paths, per-action playback, shared references and source ZIP contents. [Manager tests](../../../games/breakwater/tests/manager.gd) exercise input, inspection, UV fitting, scope, restore, save, undo, cancel and a cast from the reloaded map.
