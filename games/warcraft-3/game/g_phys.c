/*
 * g_phys.c — Server-side physics and collision resolution.
 *
 * G_RunEntity() is called every game frame for each live entity.  It
 * dispatches on the entity's movetype:
 *   MOVETYPE_STEP        — ground-hugging units; snaps Z to terrain height.
 *   MOVETYPE_FLYMISSILE  — projectiles; moves toward goalentity and deals
 *                          damage on arrival (SV_Physics_Toss).
 *   MOVETYPE_LINK        — entities locked to another entity's position.
 *
 * After all entities have moved, G_SolveCollisions() resolves overlapping
 * entity pairs by pushing them apart.  Moving units share the separation
 * proportionally based on their remaining distance to their goal, which
 * prevents deadlocks when many units converge on the same destination.
 */
#include "g_local.h"
#include "skills/s_skills.h"

/* Hero per-attribute regen bonuses (WC3 Units\MiscGame.txt):
 * StrRegenBonus=0.05 HP/sec per Strength, IntRegenBonus=0.05 mana/sec per
 * Intelligence.  hero.str/intel are 0 on non-heroes, so this only affects heroes. */
#define STR_REGEN_BONUS 0.05f
#define INT_REGEN_BONUS 0.05f

/* IS_HOLLOW is shared and lives in g_local.h. */
#define IS_STATIC(ent) (ent->movetype == MOVETYPE_NONE)
#define IS_MOVING(ent) (ent->currentmove && ent->currentmove->proc == CAbilityMove)
extern void spell_run_frame(edict_t *ent);

void G_PushEntity(edict_t *ent, float distance, vec2_t const *direction) {
    ent->s.origin2 = Vector2_mad(&ent->s.origin2, distance, direction);
    ent->s.origin.x = ent->s.origin2.x;
    ent->s.origin.y = ent->s.origin2.y;
    if (ent->s.flags & EF_FOW_BLOCKER) G_FowMarkBlockersDirty();
    gi.LinkEntity(ent);
}

void G_PushEntity3(edict_t *ent, float distance, vec3_t const *direction) {
    ent->s.origin = Vector3_mad(&ent->s.origin, distance, direction);
    /* Keep the shared 2D gameplay position in sync with the rendered 3D
     * projectile position. Warcraft spell missiles use origin2 for swept
     * collision and targeting while physics advances origin in 3D. */
    ent->s.origin2 = MAKE(vec2_t, ent->s.origin.x, ent->s.origin.y);
    if (ent->s.flags & EF_FOW_BLOCKER) G_FowMarkBlockersDirty();
    gi.LinkEntity(ent);
}

void SV_Physics_Step(edict_t *ent) {
    M_CheckGround(ent);
}

/* Missile entities use the same snapshot/model path as ordinary units, but
 * they do not run monster_think() and therefore never select/advance an MDX
 * sequence on their own. Start with authored Birth launch art when available,
 * then transition to the Stand travel loop. Keeping this state on the server
 * means the existing entity snapshot contract remains sufficient for every
 * client renderer. */
void G_StartProjectilePresentation(edict_t *ent) {
    animation_t const *anim;

    if (!ent) return;
    ent->s.flags |= EF_NOT_SELECTABLE;
    ent->s.renderfx |= RF_NO_SHADOW;
    if (!ent->s.model) return;

    anim = G_GetAnimation(ent->s.model, "Birth");
    if (!anim) anim = G_GetAnimation(ent->s.model, "Stand");
    ent->animation = anim;
    if (anim) ent->s.frame = anim->interval[0];
}

/* Preserve an authored impact sequence after a projectile resolves. Some WC3
 * missile models (including FrostBoltMissile) use Death for their hit burst
 * and impact sound. Gameplay damage is already resolved; this is only the
 * short-lived networked visual that lets clients cross those MDX event keys. */
bool G_StartProjectileDeathPresentation(edict_t *ent) {
    animation_t const *anim;

    if (!ent || !ent->s.model) return false;
    anim = G_GetAnimation(ent->s.model, "Death");
    if (!anim || anim->interval[1] <= anim->interval[0]) return false;

    ent->animation = anim;
    ent->s.frame = anim->interval[0];
    ent->goalentity = NULL;
    ent->movetype = MOVETYPE_NONE;
    ent->currentmove = NULL;
    ent->aiflags |= AI_PROJECTILE_DEATH_PRESENTATION;
    ent->freetime = G_Time() + (anim->interval[1] - anim->interval[0]);
    return true;
}

void G_AdvanceProjectilePresentation(edict_t *ent) {
    animation_t const *anim = ent->animation;
    uint32_t step;
    uint32_t next;

    /* Save/load does not need a new pointer contract: reacquire the sequence
     * from the already-networked model when a live missile has no cached
     * animation pointer. */
    if (!anim && ent->s.model) {
        G_StartProjectilePresentation(ent);
        anim = ent->animation;
    }
    if (!anim || anim->interval[1] <= anim->interval[0]) return;

    step = (uint32_t)MAX(1.0f, FRAMETIME);
    next = ent->s.frame + step;
    if (next >= anim->interval[1]) {
        /* An authored projectile Birth plays once before its Stand travel
         * loop. Ordinary missiles still start directly in Stand. */
        if (G_AnimationHasPrimary(anim, "birth")) {
            animation_t const *stand = G_GetAnimation(ent->s.model, "Stand");
            if (stand) {
                ent->animation = stand;
                ent->s.frame = stand->interval[0];
                return;
            }
        }
        if (anim->flags & 1)
            next = anim->interval[1] - 1;
        else
            next = anim->interval[0] + (next - anim->interval[0]) %
                   (anim->interval[1] - anim->interval[0]);
    }
    ent->s.frame = next;
}

/* The unit origin already includes its support surface and current FlyHeight.
 * ImpactZ is the model-local offset above that origin. */
static vec3_t projectile_unit_aim(edict_t const *unit) {
    vec3_t aim = unit->s.origin;
    aim.z += G_UnitImpactZ(unit->class_id);
    return aim;
}

/* Called at launch and again at the contact point on a Defend return. */
void G_BeginAttackFlight(edict_t *ent) {
    attackMissile_t *flight = ent->missile;
    vec2_t aim;

    if (ent->aiflags & AI_PROJECTILE_FIXED_TARGET) {
        aim = G_GetChannel(ent)->origin;
    } else {
        flight->target_spawn_time = ent->goalentity->spawn_time;
        flight->aim = projectile_unit_aim(ent->goalentity);
        aim = ent->goalentity->s.origin2;
    }
    flight->arc_height = flight->arc * Vector2_distance(&ent->s.origin2, &aim);
    flight->base_z = ent->s.origin.z;
    flight->progress = 0.0f;
    ent->s.angle = atan2f(aim.y - ent->s.origin.y, aim.x - ent->s.origin.x);
}

/* Speed is measured across the map. Consume the same fraction of the
 * remaining baseline and arc each tick. A target turning away can extend
 * flight time without winding the parabola backwards or adding lift twice. */
static bool attack_flight_arrived(edict_t *ent, vec3_t const *target) {
    attackMissile_t *flight = ent->missile;
    vec3_t delta = Vector3_sub(target, &ent->s.origin);
    vec2_t const planar = MAKE(vec2_t, delta.x, delta.y);
    float const remaining = Vector2_len(&planar);
    float const step = ent->velocity * FRAMETIME;

    if (remaining > 0.0f) ent->s.angle = atan2f(delta.y, delta.x);
    if (remaining <= step || !(step > 0.0f)) {
        ent->s.origin = *target;
        gi.LinkEntity(ent);
        return true;
    }

    float const fraction = step / remaining;
    flight->base_z += (target->z - flight->base_z) * fraction;
    flight->progress += (1.0f - flight->progress) * fraction;
    float const t = flight->progress;
    float const z = flight->base_z + 4.0f * flight->arc_height * t * (1.0f - t);
    delta.x *= fraction;
    delta.y *= fraction;
    delta.z = z - ent->s.origin.z;
    G_AdvanceProjectilePresentation(ent);
    G_PushEntity3(ent, 1.0f, &delta);
    return false;
}

/* Attack missiles own their launch snapshot. Spells retain their individual
 * end callbacks and three-dimensional travel contracts. */
void SV_Physics_Toss(edict_t *ent) {
    attackMissile_t const *flight = ent->missile;
    edict_t *primary = ent->goalentity;
    vec3_t target;
    bool const fixed = (ent->aiflags & AI_PROJECTILE_FIXED_TARGET) != 0;
    if (fixed) {
        channel_t const *cast = G_GetChannel(ent);
        assert(cast);
        target = MAKE(vec3_t, cast->origin.x, cast->origin.y, CM_GetHeightAtPoint(cast->origin.x, cast->origin.y));
        if (primary && (!primary->inuse || primary->spawn_time != cast->target_spawn_time)) primary = NULL;
    } else {
        if (primary && (!primary->inuse || (flight && primary->spawn_time != flight->target_spawn_time)))
            primary = NULL;
        if (flight && flight->locked_aim) {
            target = flight->aim;
        } else {
            if (!primary) { G_FreeEdict(ent); return; }
            target = projectile_unit_aim(primary);
        }
    }

    if (!flight) {
        vec3_t dir = Vector3_sub(&target, &ent->s.origin);
        float const distance = ent->velocity * FRAMETIME;
        if (Vector3_len(&dir) < distance) {
            if (ent->currentmove && ent->currentmove->endfunc) ent->currentmove->endfunc(ent);
            else G_FreeEdict(ent);
        } else {
            Vector3_normalize(&dir);
            ent->s.angle = atan2f(dir.y, dir.x);
            G_AdvanceProjectilePresentation(ent);
            G_PushEntity3(ent, distance, &dir);
        }
        return;
    }

    if (!attack_flight_arrived(ent, &target)) return;
    edict_t *attacker = ent->owner;
    if (!attacker || !attacker->inuse || !attacker->unit_state || attacker->spawn_time != flight->owner_spawn_time) {
        G_FreeEdict(ent);
        return;
    }
    /* Defend must start its return at the actual contact point. A former
     * occupant of a reused slot can neither reflect nor take a direct hit. */
    if (!fixed && primary && S_UnitProjectileHit(ent)) return;
    if (fixed) {
        S_ResolveArtilleryPointHitWithArrow(attacker, primary, &ent->s.origin2, ent->damage,
            G_GetArtillery(ent), flight->arrow_ability, flight->arrow_level);
    } else if (G_GetArtillery(ent)) {
        S_ResolveMissileSplashHitWithArrow(attacker, primary, &ent->s.origin2, ent->damage,
            G_GetArtillery(ent), flight->arrow_ability, flight->arrow_level);
    } else if (primary) {
        /* Direct missiles retain their unit even when the art flies to a
         * locked point. Apply current mitigation to the launch-time roll. */
        int const damage = G_AttackDamageWithType(attacker, primary, ent->damage, flight->attack_type);
        S_ResolveAttackHitWithArrow(attacker, primary, damage, flight->arrow_ability, flight->arrow_level);
    }
    if (!G_StartProjectileDeathPresentation(ent)) G_FreeEdict(ent);
}

void SV_Physics_Link(edict_t *ent) {
    vec3_t const old = ent->s.origin;
    ent->s.origin = ent->goalentity->s.origin;
    if (ent->status_effect_code != WC3_EFFECT_SHOP_PATRON_ARROW)
        ent->s.angle = ent->goalentity->s.angle;
    if ((ent->s.flags & EF_FOW_BLOCKER) && memcmp(&old, &ent->s.origin, sizeof(old))) G_FowMarkBlockersDirty();
}

/* Whether a unit's hit points regenerate right now, per its WC3 regenType
 * ("uhrt": always / night / blight / none).  Unknown/missing defaults to
 * always, which is the most common case. */
static bool G_UnitRegeneratesHP(edict_t const *ent) {
    cstring_t const type = ent->data.UnitBalance->healthRegenType;
    if (!type || !*type) {
        return true;
    }
    if (!strcmp(type, "none")) {
        return false;
    }
    if (!strcmp(type, "night")) {
        return G_IsNight();
    }
    if (!strcmp(type, "blight")) {
        return G_IsPointBlighted(&ent->s.origin2);
    }
    return true; /* "always" */
}

/* Per-entity update called every game frame.  Runs physics based on movetype,
 * then calls the entity's think function, and finally compresses health/mana
 * into the 8-bit stat fields that are sent to clients. */
void G_RunEntity(edict_t *ent) {
    if (!ent->inuse) return; /* defensive: freed edicts carry no simulation state */
    if (ent->aiflags & AI_PROJECTILE_DEATH_PRESENTATION) {
        if (G_Time() >= ent->freetime) {
            G_FreeEdict(ent);
            return;
        }
        if (ent->animation && ent->animation->interval[1] > ent->animation->interval[0]) {
            ent->s.frame = MIN(ent->s.frame + (uint32_t)MAX(1.0f, FRAMETIME),
                               ent->animation->interval[1] - 1);
        }
    }
    /* Swallowed units retain their handle and HP but do not move, cast,
     * regenerate, expire statuses or run ordinary world simulation. */
    if (ent->aiflags & AI_DEVOURED) return;
    bool const world_active = G_UnitIsWorldActive(ent);
    spell_run_frame(ent);
    /* A validated empty timed-status index cannot expire or tick anything.
     * Keep the unindexed case: newly spawned/restored or explicitly edited
     * status arrays must still be rebuilt by unit_updatestatuses(). */
    if (ent->unit_state &&
        ent->unit_state->timed_status_update_mask != (1u << MAX_UNIT_STATUSES))
        unit_updatestatuses(ent);
    if (world_active) {
        SAFE_CALL(ent->prethink, ent);
        switch (ent->movetype) {
            case MOVETYPE_STEP: SV_Physics_Step(ent); break;
            case MOVETYPE_FLYMISSILE: SV_Physics_Toss(ent); break;
            case MOVETYPE_LINK: SV_Physics_Link(ent); break;
            default:
//            gi.error("SV_Physics: bad movetype %d", edict->movetype);
                break;
        }
    }
    G_RunConstructionFrame(ent);
    G_RunBuildingUpgradeFrame(ent);
    if (world_active) SAFE_CALL(ent->think, ent);
    /* Victim lift must advance even while stunned (monster_think returns
     * before its usual movement/ground-height refresh). */
    if (ent->inuse && G_GetImpaleLift(ent) && (world_active || M_IsDead(ent)))
        S_ImpaleLiftUpdate(ent);
    if (world_active) G_RunDestructableAnimation(ent);
    /* Mana regeneration (WC3 'umpr', mana/second), plus a hero's Intelligence
     * regen bonus (MiscGame IntRegenBonus = 0.05 mana/sec per Intelligence;
     * hero.intel is 0 for non-heroes). */
    if (ent->mana.max_value > 0 && ent->mana.value > ent->mana.max_value) {
        /* Excess from Siphon Mana decays until the ordinary maximum, but the
         * active Siphon channel temporarily suspends that decay. */
        float const rate = S_ManaExcessDecayRate(ent);
        ent->mana.value = MAX(ent->mana.max_value, ent->mana.value - rate * (FRAMETIME / 1000.0f));
    } else if (ent->mana.max_value > 0 && ent->mana.value < ent->mana.max_value) {
        float const natural = !S_UnitAbilityEvent(ent, A_NATURAL_MANA_REGEN_BLOCKED) ?
            ent->data.UnitBalance->manaRegen : 0.0f;
        float const rate = natural + (ent->unit_state ? ent->unit_state->mana_regen_bonus : 0)
                 + (float)(ent->unit_state ? ent->unit_state->hero.intel : 0) * INT_REGEN_BONUS + S_BrillianceManaRegen(ent)
                 + S_RegenerationManaAura(ent);
        ent->mana.value = MIN(ent->mana.max_value, ent->mana.value + rate * (FRAMETIME / 1000.0f));
    }
    /* Hit-point regeneration (WC3 'uhpr', HP/second), plus a hero's Strength
     * regen bonus (MiscGame StrRegenBonus = 0.05 HP/sec per Strength).  Gated by
     * the unit's 'uhrt' regenType: "always" any time, "night" only at night
     * (night elves), "blight" only on the authoritative Blight pathing field,
     * "none" never.  Living, wounded units only. */
    if (ent->data.UnitBalance && ent->health.max_value > 0 && ent->health.value > 0 &&
        (ent->health.value < ent->health.max_value ||
         (G_UnitRegeneratesHP(ent) && ent->data.UnitBalance->healthRegen < 0.0f))) {
        float const aura = S_RegenerationHealthAura(ent);
        float const rejuv = S_RejuvHealRate(ent);
        float rate = aura + rejuv;
        bool const natural = G_UnitRegeneratesHP(ent);
        if (natural)
            rate += ent->data.UnitBalance->healthRegen +
                    (float)(ent->unit_state ? ent->unit_state->hero.str : 0) * STR_REGEN_BONUS +
                    S_UnholyHealthRegen(ent) + (ent->unit_state ? ent->unit_state->health_regen_bonus : 0.0f);
        if (rate != 0.0f) {
            G_AddHealth(ent, rate * (FRAMETIME / 1000.0f));
            /* Negative authored regen (Phoenix: -25 HP/sec) must be lethal;
             * G_AddHealth intentionally has no generic death side effects. */
            if (ent->health.value <= 0.0f && ent->die && !(ent->svflags & SVF_DEADMONSTER))
                ent->die(ent, NULL);
        }
    }
    /* Unholy Frenzy drains HP at DataB HP/sec regardless of current health. */
    { float const drain = S_UnholyFrenzyLifeDrain(ent); if (drain > 0.0f && ent->health.value > 0) G_AddHealth(ent, -drain * (FRAMETIME / 1000.0f)); }
    /* Soul Burn deals DataA damage per second to the afflicted unit. */
    { float const rate = S_SoulBurnDamageRate(ent); if (rate > 0.0f && ent->health.value > 0) G_AddHealth(ent, -rate * (FRAMETIME / 1000.0f)); }
    ent->s.stats[ENT_HEALTH] = compress_stat(&ent->health);
    ent->s.stats[ENT_MANA] = compress_stat(&ent->mana);
    if (ent->currentmove) {
        ent->s.ability = GetAbilityIndex(ent->currentmove->proc);
    } else {
        ent->s.ability = 255;
    }
    ent->s.class_id = ent->class_id;
}

inline bool M_CheckCollision(vec2_t const *origin, float radius) {
    for (edict_t *a = globals.edicts; a - globals.edicts < globals.num_edicts; a++) {
        vec2_t d = Vector2_sub(&a->s.origin2, origin);
        if (IS_HOLLOW(a))
            continue;
        if (IS_STATIC(a))
            continue;
        if (Vector2_len(&d) < radius + a->collision)
            return true;
    }
    return false;
}

/* Collision is now enforced at move time: unit_trymove() (skills/s_move.c) only commits
 * a step into a position free of terrain and other units, so units never end up
 * overlapping through normal movement and there is nothing left to push apart
 * here.  The old penalty solver shoved idle bystanders out of the way — which
 * never happens in WC3 — so it is retired.  G_SolveCollisions is kept as a
 * documented no-op so the frame loop (g_main.c) and the test suite retain a
 * stable symbol; spawn/teleport overlaps are resolved at the source by
 * nearest-free-space placement (SP_FindEmptySpaceAround) and by the
 * "don't deepen penetration" rule in move_is_valid().
 *
 * The query helpers it used are retired with it; left commented in case a
 * future global de-overlap pass is ever needed.  (Linux -Wall would warn that
 * these are unused.) */
// static edict_t const *phys_current_entity = NULL;
// static bool FilterColliders(edict_t const *ent) {
//     return ent != phys_current_entity && !IS_HOLLOW(ent);
// }
// #define MAX_COLLIDERS 256
// static edict_t *sv_colliders[MAX_COLLIDERS];

void G_SolveCollisions(void) {
}
