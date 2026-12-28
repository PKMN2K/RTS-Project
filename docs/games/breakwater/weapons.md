# Weapons and Abilities Editor

![A Helix cannon in the weapon inspector with Halcyon's three active abilities](weapons.jpg)

## Try Stormwatch

Launch **Weapons-Editor.cmd** on Windows or **./Weapons-Editor.sh** on Linux. In a source checkout, build the extension, import the project and run `godot --path games/breakwater/godot -- --weapons-editor`. The launcher opens an untitled copy of [Stormwatch](../../../games/breakwater/examples/Stormwatch.bwmap). You can also open that file with F3, or use **F6** on your own draft.

1. In **Weapons**, select **Helix cannon**. Try adding two points of damage. Click **Projectile** to adjust its appearance. The preview uses the selected unit's portrait. Click **Impact** to return to damage and targeting.
2. Choose **Abilities** and click **Arc lightning**. Try a radius of 3.5 cells. The number beside a definition counts linked types, including buildings. Duplicate a definition to change just one type.
3. Press **F5**. The Halcyon is the first caster in your starting group. Press **X** to raise its shield, then **Z** and click between the two red vehicles just below the relay. **C** pushes nearby enemies away from the fighter.
4. Click the blue Sentinel near the lower left. Press **X** and click an enemy to put it in stasis, or use **Z** on damaged allies. Press **Tab**, then **Q** to train another Halcyon at the Sentinel.
5. **F6** returns to combat editing. **F4** switches to [Objects](objects.md) to change the model, flight or production. **F3** returns from play to the [map](README.md#world-editor). **Ctrl+S** saves a new map.

![An area strike and a shield in the Stormwatch skirmish](powers.jpg)

[Watch the editor and skirmish walkthrough](stormwatch.mp4)

Press **F7** to [assign an animation](manager.md) to each ability slot. The clip plays after a successful cast. Changing a slot's power keeps that slot's animation choice.

## Build a loadout

Choose the unit or building in the right column. Use **New weapon**, **New ability** or **Duplicate**. Name it, change its settings, then press **Assign** beside the weapon or a power slot. The three slots correspond to **Z**, **X** and **C**. Click a linked name to edit that entry. **Move** puts a power in an empty slot. **Swap** exchanges two assigned powers. The cross clears a slot. Removing a shared weapon restores the type's local F4 weapon, including its previous target mask. Set that mask to **Unarmed** for a caster that only uses powers.

- Up to 64 named definitions share one library on each map. **Ctrl+F** searches names and effect types. **Ctrl+D** duplicates. Copy and Paste transfer one definition between maps in the current session. Unassign a definition everywhere before deleting it.
- **Apply to map** and **F6** commit all pending changes as one undo step. **F4** keeps them pending. **Cancel** discards both object and combat edits after confirmation. F5 applies the edit and tests the current draft.
- **Export type** in F4 includes the equipped definitions and the non-core producer's equipment. Drop [Halcyon.bwobject](../../../games/breakwater/examples/Halcyon.bwobject) on a new map to import the fighter and Sentinel. Place both in the Units palette. An import reuses identical equipment and gives conflicting entries new names and IDs.

### Weapons and projectiles

A beam resolves immediately. Bolts, shells and missiles track a live target. Their flight time is the launch distance divided by speed, rounded up to a 0.1 s tick. A shot travels after its shooter dies and dissipates if its target is lost. Arc, width, trail length and tint affect presentation. Shots pass over intervening scenery. A curved shot and a straight shot at the same speed arrive together.

- Range, radius and speed use map cells and cells per second. Cooldown is the delay between shots. Damage per second in the preview assumes an unarmored primary target and excludes splash.
- Splash is a percentage of base damage to other enemies in the radius. The primary takes one hit. Ground includes buildings. The target mask also limits splash. Armor reduces each hit to a minimum of half a point. A live shield absorbs the remaining damage before health is lost.
- The default island and earlier maps keep their original weapon values. The bot uses the same equipped weapons. Active abilities are player commands and the wave bot does not choose casts.

### Abilities

A single target requires a valid unit or building. An area needs a point within range. The caster option triggers immediately. Radius zero affects one target, while a positive radius affects all eligible targets around the origin. Offensive effects centered on the caster require a radius. Esc or right-click cancels aiming.

| Effect | Targets | What to tune |
| --- | --- | --- |
| Lightning | Enemy | Damage per victim after checking range and target layer |
| Repair | Friendly | Health restored, capped at maximum |
| Shield | Friendly | Absorption in HP and duration. A weaker shield cannot replace a stronger one |
| Stasis | Enemy | Duration of movement, attack and casting lock. Energy regeneration also pauses |
| Push and pull | Enemy mobile units | Distance away from or toward the caster. Bodies in the same plane stop displacement. Ground units also stop at blocked terrain |
| Overdrive | Friendly mobile units | Extra movement speed as a percentage of base speed and duration. Recasting replaces the bonus |

The command card shows the first selected caster with any powers. Click one unit or building to control its powers directly. Only that caster pays energy and starts a cooldown. Each type starts at its chosen energy capacity and recovers the specified amount per second. A rejected command or a cast that affects nobody spends nothing. Active timers run on simulation ticks and stop while the match is paused.

## Data and runtime

- [armory_editor.gd](../../../games/breakwater/godot/armory_editor.gd) shares the Object Editor working copy. [armory.gd](../../../games/breakwater/godot/armory.gd) defines templates, appearance bounds and display units. [objects.gd](../../../games/breakwater/godot/objects.gd) validates and remaps links. Map v3 and object v2 include an `armory` array, positive IDs 1–64, a `weapon` reference and three `slots` per type. Zero means local weapon or empty power. Equipment effect zero denotes a weapon. Effects 1–7 follow the table above with push 5 and pull 6. Aim IDs 0–2 denote unit, point and caster. Earlier v1/v2 maps and v1 objects migrate on read. Saving uses the new format.
- [scenario.c](../../../games/breakwater/game/scenario.c) supplies numeric bounds through operation 15. The client resolves the weapon into a copy of each type before submitting operation 14. Operation 16 stages a power with kind, slot, field index and value. PLAY checks the staged data before replacing a match. Range, velocity, displacement and radius use hundredths. Time uses 100 ms ticks. Arc height, width and trail are visual settings.
- [combat.c](../../../games/breakwater/game/combat.c) owns travel, post-armor absorption, timed effects and cast checks. Operation 17 takes a one-bit caster mask, a zero-based slot, then unit ID or point coordinates in hundredths. The result includes a bit mask of affected slots. Errors 7–11 mean cooldown, energy, range, stasis and no effect. Unit snapshot columns 12–19 contain energy, shield HP, stasis ticks, overdrive ticks, shot travel ticks and three cooldowns. A victim in column 10 marks a shot launch. Incoming missiles use spawn serials to prevent damage to a replacement in the same slot.
- The two optional level callbacks in the shared order and attack code are installed only by Breakwater. Other hosts retain the immediate damage path. There are no changes to the network protocol or engine saves.
- Run `make -f games/breakwater/Makefile check` for the native scheduler and Godot viewport tests. [combat.c tests](../../../games/breakwater/tests/combat.c) cover interrupted flights, status expiry and targeting. [Armory tests](../../../games/breakwater/tests/armory.gd) cover file validation and transfer. [Input tests](../../../games/breakwater/tests/weapons.gd) exercise the editor, saving, slot swaps and Stormwatch casts. Use `make test-sc2 test-sc2-engine opensc2` and `make test` to verify the shared game paths.
