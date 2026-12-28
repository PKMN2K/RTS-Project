# Unit and Building Editor

![Sunwing in the Object Editor with editable weapons, movement, production and M3 preview](objects.jpg)

[Watch the 20-second walkthrough](object-editor.mp4) to see both inspectors, map placement and production in the test match.

Press **F6** to open [Weapons and Abilities](weapons.md). Give a type a shared weapon or up to three powers. **F4** brings you back with edits intact. The shared weapon takes precedence until you clear the link. Type exports include the linked equipment of both the type and its producer.

## Train your first custom fighter

1. Extract the entire package and run **Object-Editor.cmd** on Windows or **./Object-Editor.sh** on Linux. This opens a working copy of [Sunwing](../../../games/breakwater/examples/Sunwing.bwmap). From an existing map, press **F4** or click **Objects**. Double-click a type in the Units palette to edit it.
2. Choose **Sunwing** and click **Duplicate**. Type a unique name. Try 250 health, 7 range and 1 second between shots. Click a number to type, or use the plus and minus buttons. Gold numbers show differences from the starting template.
3. Check **Trained at**. This fighter uses **Aegis Mast**. The example already has one on each side. On a new map, place one for Blue to enable the production card.
4. Click **Place on map**, then click to deploy a copy. Use **Mirror** for an opposing copy. Save with **Ctrl+S**. A change to a type applies to every copy of it on this map, including later reinforcements.
5. Press **F5** to test. Press **Tab** or use the arrows above the production cards to see the custom roster. The three cards on each page use **Q**, **W** and **E** from left to right. Select a fighter and right-click its destination. Press **F3** to return to the draft.

The [World Editor](README.md#world-editor) preserves its camera and history across playtests. Each Apply is a single undo step. **Cancel** discards only the pending object edits. **Reset** returns the selected type to its starting template. **Delete** is available for unused custom types. Remove placed instances and reassign any dependent units first.

## Configure a building

![Aegis Mast's targeting, income, footprint and production settings](buildings.jpg)

Choose **+ Building** for a compact Outpost, or duplicate the Core for a larger structure. Change its footprint, health and armor. Set the weapon to **Air only** for a defense tower or **Unarmed** for an economic building. Choose **Assign a unit** to move a production card here. You can return a unit to the core from the same list. A unit can also be set to **Map only** in its own panel.

The original core on each side is the victory objective. A duplicate is an ordinary support building. Buildings occupy land, stay in position, defend automatically when armed and cannot capture the relay. A 3 × 3 or 5 × 5 footprint needs a clear square of that size for placement. Collision is circular. Buildings and mobile units share the 14 starting and deployed slots on each side in addition to the core.

Blue gets the sum of its buildings’ income every second plus the relay bonus while held. Red uses scripted waves. Blue shares one production queue. When the first matching building is lost, the next surviving one takes over. A queued unit with no surviving producer or launch site is refunded on completion. A producer is required for new orders. Building placement is an editor action. In-match construction, workers and tech trees are outside this release.

## Add an M3

Click **Models & textures** or press **F7** to edit the selected appearance. [Replace a DDS, link multiple types or choose an animation for each action](manager.md). Use **F4** to return to the same draft.

Use **Import M3** or drop a community-authored MD34 model onto the open inspector. Keep its referenced DDS textures beside it. Drag the preview to rotate it. Switch between Blue and Red, select an animation, adjust visual scale and turn the forward axis in 90° steps. Movement and targeting are independent of the mesh. For example, a ground unit with a ship appearance still needs a bridge until you change its movement to Air.

- **Model Bay** in the file selector follows the device’s F2 choice for the underlying template.
- A named built-in model pins that asset independently of local choices.
- An imported file embeds the mesh and the DDS files used by supported materials. The map and exported type remain self-contained after moving them. Import failures leave the last valid model intact. Total embedded assets are limited to 32 MiB per file before base64 encoding.

See [M3 and DDS compatibility](models.md#supported-subset) for supported versions, materials and animations. The editor loads models and stores their original bytes. It does not author mesh geometry or write new M3 animation tracks.

## Reuse and share

**Ctrl+F** searches names and categories. **Ctrl+D** duplicates a type. **Copy** and **Paste** work across maps while the app is open. When typing, Ctrl+C and Ctrl+V still work on text. For another session or another person, use **Export type**. **Import type** accepts a `.bwobject` file. Dropping [Sunwing.bwobject](../../../games/breakwater/examples/Sunwing.bwobject) on a new map imports the fighter and its production building. Choose the building separately to place it.

An exported unit carries its non-core production building. An exported building contains the building itself. Unit definitions own their factory link. Export the unit to take the pair. Imports allocate unused IDs and resolve duplicate names. The library holds 24 types including five standard templates and 19 custom types.

## Implementation and tests

[object_editor.gd](../../../games/breakwater/godot/object_editor.gd) stages edits on a working copy, using [inspector_ui.gd](../../../games/breakwater/godot/inspector_ui.gd) for native controls. [objects.gd](../../../games/breakwater/godot/objects.gd) validates the type library and assigns stable numerical keys. [scenario.c](../../../games/breakwater/game/scenario.c) defines the template data and bounds. [battle.c](../../../games/breakwater/game/battle.c) owns the active catalog, production, income, combat and placement rules.

- Local extension operation 15 returns standard templates and ordered field bounds without touching a live match. Between BEGIN and PLAY, operation 13 defines a type using its ID and base. Operation 14 writes one field using the type ID, zero-based field index and integer value. Invalid types or references prevent PLAY from replacing the match. RESET selects the original island catalog.
- Map version 2 introduced `objects` and `assets`. Version 3 adds the [armory and equipment links](weapons.md#data-and-runtime). Object 0 is the core, 1–3 are the original units, 4 is reserved for the relay, 5 is Outpost and 6–24 are custom. Movement speed, altitude and range are in hundredths of a cell. Delay and training time are in tenths of a second. Target bits 1 and 2 enable ground and air. Producer −1 means map only. The Core and Outpost bases designate stationary types. The ID identifies a critical core.
- Model −1 inherits the local profile. Values 0–3 select the included files. Values 4 and up index embedded assets starting at 4. The saved record holds a basename, mesh bytes and texture bytes by lowercase basename. Only in-memory lookups are used for embedded assets. The document limit is 46 MiB including JSON overhead. Version 1 maps load with the standard templates. Version 2 maps start with local weapons and empty ability slots. Saving writes [version 4](triggers.md#map-format-and-runtime) and requires the updated client to reopen. Engine saves and network formats remain unchanged.
- Object packages use temporary IDs 6 for the requested object and 7 for an optional production building. Version 2 bundles each referenced weapon or ability once. Version 1 packages still import. Import remaps references before inserting either type. Drop unused objects via Delete to reclaim a slot.
- Run `make -f games/breakwater/Makefile check` from the repository root. [Native tests](../../../games/breakwater/tests/skirmish.c) cover the live battle and invalid commands. [Map tests](../../../games/breakwater/tests/objects.gd) check version migration, embedded material and clip loading, bad fields and launch. [Input tests](../../../games/breakwater/tests/inspector.gd) exercise the editor, production cards, sharing and stock reset. For direct launch after building the library, use `godot --path games/breakwater/godot -- --object-editor`.
