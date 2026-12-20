/* Shared OpenRealm RTS movement, spatial contacts and order scheduler. Include after g_unit.h. */
#define SC2_MOVE_SPEED  6.0f // world units/second; existing SC2 simulation speed
#define SC2_MOVE_EPS    0.25f // world units; existing destination arrival tolerance
#define SC2_MAX_COLLIDERS 256 // entities/query; bounds local collision candidates

static uint32_t SC2_EdictNumber(edict_t const *ent) {
    if (!ent || ent < sc2_edicts || ent >= sc2_edicts + sizeof(sc2_edicts) / sizeof(*sc2_edicts)) {
        return SC2_MAX_EDICTS;
    }
    return (uint32_t)(ent - sc2_edicts);
}

/* Flying movers retain their catalog-authored clearance while crossing terrain tiers. */
static void SC2_LinkUnit(edict_t *ent) {
    uint32_t number = SC2_EdictNumber(ent);
    float terrain = sc2_edicts[number].move.flying ? SC2_MapAirHeightAtPoint(ent->s.origin2.x, ent->s.origin2.y) :
                                              SC2_MapHeightAtPoint(ent->s.origin2.x, ent->s.origin2.y);

    ent->s.origin.x = ent->s.origin2.x;
    ent->s.origin.y = ent->s.origin2.y;
    ent->s.origin.z = terrain + sc2_edicts[number].move.height;
    gi.LinkEntity(ent);
}

/* Snapshot frames address the M3 sequence timeline, not the server's absolute clock. */
static void SC2_UnitAnimation(edict_t *ent, cstring_t name) {
    sc2MoveState_t *move = &sc2_edicts[SC2_EdictNumber(ent)].move;
    move->anim = G_GetAnimation(ent->s.model, name);
    move->animtime = gi.GetTime();
    if (!move->anim) {
        fprintf(stderr, "SC2: unit %u model %u has no '%s' animation\n", ent->s.number, ent->s.model, name);
        return;
    }
    ent->s.frame = move->anim->interval[0];
}

void SC2_StopUnit(edict_t *ent) {
    uint32_t number = SC2_EdictNumber(ent);
    if (number >= SC2_MAX_EDICTS) {
        return;
    }
    sc2_edicts[number].move.moving = false;
    SC2_UnitAnimation(ent, "Stand");
    ent->s.ability = 0;
}

void SC2_UpdateUnit(edict_t *unit) { SC2_UnitChanged(unit); }
void SC2_SetUnitAnimation(edict_t *unit, cstring_t name) { SC2_UnitAnimation(unit,name); }

void SC2_OrderMove(edict_t *ent, vec2_t const *target) {
    uint32_t number = SC2_EdictNumber(ent);
    vec2_t pathable = *target;

    if (number >= SC2_MAX_EDICTS || !sc2_edicts[number].move.mobile || !SC2_UnitCanMove(number)) {
        return;
    }
    if (!sc2_edicts[number].move.flying && !CM_ClosestPathablePointForRadius(target, ent->collision, &pathable)) return;
    sc2_edicts[number].move.target = pathable;
    sc2_edicts[number].move.moving = true;
    sc2_edicts[number].move.path.valid = false;
    sc2_edicts[number].move.speed = sc2_edicts[number].unit.initialized ? sc2_edicts[number].unit.speed : SC2_MOVE_SPEED;
    sc2_waypoints[number].s.origin2 = pathable;
    sc2_waypoints[number].s.origin.z = SC2_MapHeightAtPoint(pathable.x, pathable.y);
    SC2_UnitAnimation(ent, "Stand");
    ent->s.ability = 0;
}

/* Use WC3's swept static-path check for both steering candidates and committed steps. */
static bool SC2_MoveIsValid(edict_t *ent, vec2_t const *point) {
    return sc2_edicts[SC2_EdictNumber(ent)].move.flying || CM_LineIsWalkableForRadius(&ent->s.origin2, point, ent->collision);
}

static void SC2_RunUnit(edict_t *ent) {
    uint32_t number = SC2_EdictNumber(ent);
    vec2_t to_goal;
    vec2_t dir;
    float dist;
    float step;

    if (number >= SC2_MAX_EDICTS || !sc2_edicts[number].move.moving || !SC2_UnitCanMove(number)) {
        return;
    }
    to_goal = Vector2_sub(&sc2_edicts[number].move.target, &ent->s.origin2);
    dist = Vector2_len(&to_goal);
    step = sc2_edicts[number].move.speed * (FRAMETIME / 1000.0f);
    if (dist <= step + SC2_MOVE_EPS && (sc2_edicts[number].move.flying ||
        CM_LineIsWalkableForRadius(&ent->s.origin2, &sc2_edicts[number].move.target, ent->collision))) {
        ent->s.origin2 = sc2_edicts[number].move.target;
        SC2_LinkUnit(ent);
        SC2_StopUnit(ent);
        return;
    }
    /* Use the WC3 router's radius-aware direct test, cached incremental field, and bounded A* accelerator. */
    if (sc2_edicts[number].move.flying || CM_LineIsWalkableForRadius(&ent->s.origin2, &sc2_edicts[number].move.target, ent->collision)) {
        sc2_edicts[number].move.path.valid = false;
        dir = to_goal;
    } else {
        uint32_t flow = CM_RequestHeatmapForRadius(&sc2_waypoints[number], ent->collision);
        if (!flow) {
            pathAccelParams_t params = { &ent->s.origin2, &sc2_edicts[number].move.target, ent->collision, 0 };
            if (!CM_AccelerateRoute(&sc2_edicts[number].move.path, &params, &dir)) return;
        } else {
            sc2_edicts[number].move.path.valid = false;
            dir = get_flow_direction(flow, ent->s.origin2.x, ent->s.origin2.y);
            if (Vector2_len(&dir) <= 0.001f) {
                vec2_t closest;
                if (!CM_FlowCanReach(flow, ent->s.origin2.x, ent->s.origin2.y) &&
                    CM_ClosestReachablePointForRadius(&ent->s.origin2, &sc2_edicts[number].move.target, ent->collision, &closest))
                    SC2_OrderMove(ent, &closest);
                return;
            }
        }
    }
    Vector2_normalize(&dir);
    if (!(sc2_edicts[number].unit.states & (1u<<SC2_UNIT_TURN_SUPPRESSED))) ent->s.angle = atan2f(dir.y, dir.x);
    vec2_t next = Vector2_mad(&ent->s.origin2, step, &dir);
    if (!SC2_MoveIsValid(ent, &next)) {
        /* WC3 resolves blocked flow steps with local steering; SC2 previously stalled at the same corner forever. */
        routeSlide_t slide = { .ent = ent, .angle = ent->s.angle, .dist = step,
            .rings = BZ_ROUTE_SLIDE_RINGS, .valid = SC2_MoveIsValid };
        ent->s.angle = CM_SlideRoute(&slide);
        next = Vector2_mad(&ent->s.origin2, step, &MAKE(vec2_t, cosf(ent->s.angle), sinf(ent->s.angle)));
        if (!SC2_MoveIsValid(ent, &next)) return;
    }
    if (ent->order.turreted) { ent->order.turret_angle=ent->s.angle; ent->s.hover_value=SC2_PackTurretAngle(ent->s.angle); }
    if (!ent->s.ability) { SC2_UnitAnimation(ent, "Walk"); ent->s.ability = 1; }
    ent->s.origin2 = next;
    SC2_LinkUnit(ent);
}

static bool sc2_collision_filter(edict_t const *ent) {
    return ent && ent->inuse && !SC2_UnitIsBurrowed(&ent->unit) && !(ent->svflags & SVF_DEADMONSTER) && ent->s.model && ent->collision > 0;
}

static void SC2_PushEntity(edict_t *ent, float distance, vec2_t const *dir) {
    vec2_t next = Vector2_mad(&ent->s.origin2, distance, dir);
    if (!CM_LineIsWalkableForRadius(&ent->s.origin2, &next, ent->collision)) return;
    ent->s.origin2 = next;
    SC2_LinkUnit(ent);
}

static void SC2_SolveCollisions(void) {
    edict_t *colliders[SC2_MAX_COLLIDERS];

    FOR_LOOP(i, globals.num_edicts) {
        edict_t *a = &sc2_edicts[i];
        if (!sc2_edicts[i].move.mobile || sc2_edicts[i].move.flying || !a->inuse || SC2_UnitIsBurrowed(&a->unit) || a->collision <= 0) {
            continue;
        }
        uint32_t num = gi.BoxEdicts(&a->bounds, colliders, SC2_MAX_COLLIDERS, sc2_collision_filter);
        FOR_LOOP(j, num) {
            edict_t *b = colliders[j];
            uint32_t bnum = SC2_EdictNumber(b);
            float radius;
            float distance;
            vec2_t d;

            if (b == a) {
                continue;
            }
            if (bnum < SC2_MAX_EDICTS && sc2_edicts[bnum].move.mobile && bnum >= i) {
                continue;
            }
            radius = a->collision + b->collision;
            distance = Vector2_distance(&a->s.origin2, &b->s.origin2);
            if (distance >= radius || distance <= 0.001f) {
                continue;
            }
            d = Vector2_sub(&a->s.origin2, &b->s.origin2);
            Vector2_normalize(&d);
            if (bnum < SC2_MAX_EDICTS && sc2_edicts[bnum].move.mobile) {
                SC2_PushEntity(a, (radius - distance) * 0.5f, &d);
                SC2_PushEntity(b, -(radius - distance) * 0.5f, &d);
            } else {
                SC2_PushEntity(a, radius - distance, &d);
            }
        }
    }
}

static void SC2_StepUnits(void) {
    FOR_LOOP(i, globals.num_edicts) {
        if (!sc2_edicts[i].inuse) continue;
        SC2_UnitTick(&sc2_edicts[i]);
        SC2_RunOrders(&sc2_edicts[i]);
        SC2_RunUnit(&sc2_edicts[i]);
        animation_t const *anim = sc2_edicts[i].move.anim;
        if (anim && !(sc2_edicts[i].unit.states & (1u<<SC2_UNIT_PAUSED)) && anim->interval[1] > anim->interval[0])
            sc2_edicts[i].s.frame = anim->interval[0] + (gi.GetTime() - sc2_edicts[i].move.animtime) % (anim->interval[1] - anim->interval[0]);
    }
    SC2_SolveCollisions();
    CM_ProcessPathJobs(BZ_PATH_WORK_BUDGET);
}
