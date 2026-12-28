# Visual Trigger Editor

Use **F8** to script a mission on the current map. For an example, run **Trigger-Editor.cmd** on Windows or **./Trigger-Editor.sh** on Linux. This opens a working copy of [First Light](../../../games/breakwater/examples/First-Light.bwmap). After [building from source](README.md#build-from-source), run `godot --path games/breakwater/godot -- --trigger-editor`.

[Watch the 28-second walkthrough](triggers.mp4)

![A capture event with an off switch and a pair of Kestrels assigned to a tile near the relay](triggers.jpg)

## Change the rescue squad

1. Select **Air support**, then **Send reinforcements**. Change the quantity from two to three. Click the map to set their arrival point. The gold circle marks the relay. Blue and red dots show starting units.
2. Select **Display message** and update its text to match the new squad. The message and the actual deployment are separate actions.
3. Press **F5**. Blue starts in range of the relay. After four uncontested seconds the objective completes, the squad arrives and blue receives 120 alloy. Switch 1 turns on to record the capture.
4. At seven seconds Red sends a squad and orders its army toward the relay. Keep or retake control at 18 seconds or later to win. Destroying either core can end the mission sooner.
5. Press **F8** to review the trigger counts. Select a trigger for its last firing time and the number of units it could not deploy. A change to the draft hides results from the previous version. **F5** starts a fresh test. **F8** applies the draft as a single World Editor undo step. **Esc** cancels. **Ctrl+S** applies and saves the map.

![The original two reinforcements after blue captures the relay](mission.jpg)

## Build a rule

Click **New trigger** and name it. Pick an event under **When**, add up to four conditions under **If**, and choose one to six actions under **Then**. Use the arrows to change action order. **Move up** and **Move down** change the order of whole triggers. Disable a trigger to keep it for later.

| Block | Choices |
| --- | --- |
| Event | Mission start, exact time, interval, relay capture, area entry, blue kill threshold, object destroyed, blue production completed, conditions become true |
| Condition | Relay owner, minimum blue alloy, minimum or maximum living count by type, blue kills, core health below a percentage, switch value, elapsed time, area occupied |
| Action | Set or complete an objective, display a message, grant blue alloy, send reinforcements, attack-move a team's army, set a switch, end in victory or defeat |

**Match all** requires every condition. **Match any** requires at least one. An event with no conditions passes automatically. **Conditions become true** requires at least one condition and fires on a change from false to true, including on the opening frame. For example, combine an elapsed time of 30 seconds with blue relay control to allow a late capture. **Time reached** would check the relay just once at the 30-second mark.

**Run once** stops after a successful firing. **Repeat** waits for the next event. Intervals start after the first full period. A trigger fires at most once per tick, even if several units enter together. Units already in an area count on the opening frame. Ground and air units can enter areas, but only mobile ground units capture the relay.

Eight switches start off. A later rule in the list can read a switch, alloy grant or arrival from an earlier one on the same tick. **End mission** must come last in its action list and stops further evaluation. The HUD shows one current objective. Setting another replaces it. Completing it and deciding the winner are separate actions. Messages display for three seconds of simulation time, with room for the current message and seven waiting.

Turn **Automatic red waves** off to control the enemy entirely through triggers. Reinforcements arrive in groups of one to six, including custom mobile types. They defend their arrival point until ordered to move. The host chooses the nearest clear tile within eight cells, respecting movement layers, the population cap and reserved blue production slots. Blocked units are skipped. **Attack-move army** orders all mobile units on that side, including earlier arrivals.

## Map format and runtime

- [Map data](../../../games/breakwater/godot/map_data.gd) saves version 4 with a `waves` boolean and an ordered `triggers` array of up to 32 entries. Versions 1–3 open with automatic waves enabled and no rules. Save a separate copy to retain an older format. Each rule stores a unique name, `enabled`, `once`, `any`, an event and two arrays for conditions and actions. The [block definitions](../../../games/breakwater/godot/triggers.gd) set field ranges and one-based operation IDs. Unit references use [object IDs](objects.md), so renaming a unit preserves the link.
- The [editor](../../../games/breakwater/godot/trigger_editor.gd) keeps an independent draft. The [tile picker](../../../games/breakwater/godot/trigger_map.gd) stores a cell as `44 * row + column`, with zero at the upper left. The local bridge stages RULE (18), EVENT (19), IF (20), DO (21) and MISSION (22). RULE bits 0, 1 and 2 enable the trigger, select once and match any. Reinforcement arguments pack quantity and side as `10 * quantity + team`, followed by type and cell. MISSION uses 1 to disable automatic waves.
- [Scenario validation](../../../games/breakwater/game/scenario.c) checks the draft before PLAY replaces the current battle. [The rule evaluator](../../../games/breakwater/game/triggers.c) runs once on PLAY and after each 100 ms STEP in [the host](../../../games/breakwater/game/battle.c). It uses spawn serials for area entry and event latches for casualties and completed production. A core loss takes priority. A restart clears progress. Maps with enabled triggers start the clock immediately. Pausing and editing stop the clock.
- [Snapshots](../../../games/breakwater/game/snapshot.c) report `goal`, `done`, `ending`, `flags`, `notes` and sparse `fires` rows containing rule index, firing count, last tick and missed arrivals. Text stays in the active map. A nonzero ID selects the action at `1 + 6 * rule_index + action_index`. Maps contain data only. The host never executes map-supplied code.

## Verification

Run these commands at the repository root.

```sh
make -f games/breakwater/Makefile test
make -f games/breakwater/Makefile check
make test
```

[Native tests](../../../games/breakwater/tests/triggers.c) cover timing, casualties, ordered effects, custom reinforcements, production reservations, invalid drafts and restart. [Viewport tests](../../../games/breakwater/tests/triggers.gd) cover keyboard and pointer edits, save and reload, validation, history, pause, results and the example victory. Check `build/breakwater/triggers.log` for the pass marker. After exporting, keep First-Light.bwmap next to the executable. Launch the trigger shortcut, press F5 and return with F8 to verify the installed game.
