# Warcraft III Night Elf Moon Glaive (`Remg`)

## Contract

A Huntress can hit two targets with a single throw before research.
Completing Moon Glaive (`Remg`) at the Ancient of War adds a third target.
Stock damage halves on each bounce before applying each target's defenses.
A chain can strike each unit only once. For the 20 → 10 → 5 example, see
[Blizzard's Huntress reference](https://classic.battle.net/war3/nightelf/units/huntress.shtml).

The ordinary passive (`Amgl`) uses the owner's research at launch.
Custom units must list `Remg` in `UnitBalance.upgrades` to benefit.
The independent passive (`Amgr`) ignores research.

## Launch and flight

`fire_rocket` calls `S_MoonGlaiveLaunch` for the chosen `WPN_MBOUNCE` slot.
The projectile owns one `attackBounce_t` until teardown. Its component
stores scalar identities, so removing a previous victim needs no reference
fixup. A shot uses its own profile even if its owner subsequently changes
orders, completes research or switches weapons.

| Launch data | Meaning |
|---|---|
| `targCount1/2` (`utc1/2`) | Total including the primary. Zero uses a positive ability Data A or two. Eligible `Amgl` users with `Remg` gain one extra target. Eight is the chain limit. |
| `Farea1/2` | Search radius measured from actual contact. A missing or nonpositive radius uses the passive's Area, then 400 if both are absent. |
| `splashTargs1/2` (`ua1p/ua2p`) | Secondary target classes. A zero area mask uses the slot's `targs` mask. |
| `damageLoss1/2` (`udl1/2`) | Loss per bounce. Stock missing or zero uses 50%. A loss of 100% ends the chain at the primary. |

Both converted 1.31 archives give `esen` a two-target weapon, 400 radius,
900 speed and 0.10 arc. Inspect `Custom_V0/Units/UnitWeapons.slk` and
`Custom_V1/Units/UnitWeapons.slk` alongside the corresponding
`NightElfUnitFunc.txt`. The two editions have different secondary target
lists. Use `build/bin/mpqtool -data "$WC3DATA" cat Custom_V1/Units/UnitWeapons.slk`
to inspect the active data. The stock Huntress leaves damage loss blank.
The Frozen Throne's `ensh` instead has five targets and the independent
`Amgr` passive. Modern balance changes are outside this contract.

## Contact and damage

The original implementation applied every secondary hit in the primary
hit callback. It copied the primary's armor reduction to every enemy.
Now `S_ResolveDirectMissileHit` processes one impact. A successful primary
runs its usual attack listeners. A secondary applies the launch attack type
to the victim's current defense and armor, then uses the secondary damage
path. It cannot proc another orb, lifesteal or attack chain. Carry fractional
damage between legs and truncate only the next damage roll. A 100-point roll
with 25% loss gives rolls of 100, 75 and 56 even if the first target has armor.

`S_MoonGlaiveNext` looks for the nearest living, visible enemy in the radius.
It excludes wards, physical hits on Ethereal units, and previously hit
entity numbers with the same spawn time. Choose the next victim only when
the current hit lands. A replacement in the current target slot cannot inherit
the hit. A blocked hit or Defend return ends chaining.

`G_BeginAttackFlight` restarts the arc at the actual contact point with the
same missile model, speed and homing setting. Locked shots take a fresh aim
point for each leg. Only the last contact enters projectile death presentation.
The client receives ordinary entity snapshots.

## Verification

Run the following filters with both `-roc` and `-tft` after building the tests.

- `wc3_combat.bounce_*` covers flight frames, target movement, a changed slot,
  per-victim armor, blocked hits, recycled targets and a mid-chain reload.
- `wc3_spell.moon_glaive_*` covers research, revocation, the independent
  passive, custom loss and stock zero data using the attack damage point.
- `wc3_spell.ethereal_secondary_targets_reject_physical_attacks` covers
  weapon choice and magic damage against an Ethereal secondary.
- `wc3_slk.unit_weapon_target_lists_decode_to_targetflag_mask` checks
  numeric and list-shaped area masks.

For a standalone comparison, order a Huntress to attack a stationary
enemy 180 units away. Place two more enemies 300 units apart farther along
the same line. Record `EVENT_UNIT_DAMAGED` for each enemy before the next
attack. Expect two distinct impacts without research and three with `Remg`,
each weaker on identical defenders. The stock 900-speed projectile takes
more than 0.2 seconds between those 300-unit contacts. This checks the
simulation and presentation. Frame-exact timing against retail is unmeasured.

See [Attack Damage](attack-damage.md), [Research and Upgrades](research-and-upgrades.md)
and [Save and Load](save-load.md).
