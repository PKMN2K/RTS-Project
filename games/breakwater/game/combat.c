/* Native weapon travel and activated abilities. The renderer only depicts accepted commands. */
#include "games/starcraft-2/game/g_sc2_local.h"
#include "rules.h"
#include <assert.h>

#define BZ_FLIGHT_TICKS ((10*BZ_FARTHEST)/BZ_SLOWEST+1) // ticks at slowest speed plus the launch tick
/* At most one shot per occupied slot per tick. A recycled target can never inherit an old hit. */
typedef struct {
    int src, serial, team, kind, dst, life, impact;
} flight_t;
static flight_t shots[BZ_SLOTS*BZ_FLIGHT_TICKS];
static int count;
static bwState_t *state;

static bool alive(edict_t const *u) { return u->inuse && SC2_UnitAlive(&u->unit); }

/* Save launch timing with the shooter, independently of who takes damage in the splash. */
static void launch(edict_t *u,edict_t *v,sc2WeaponPresentation_t const *w) {
    int src=u->s.number,dst=v->s.number;
    bwUnit_t *row=state->units+src;
    blueprint_t const *p=plans+row->kind;
    row->victim=dst;
    if (!p->shot) {
        SC2_WeaponDamage(u,v,w);
        return;
    }
    float d=Vector2_distance(&u->s.origin2,&v->s.origin2);
    int t=(int)ceilf(d*1000.f/p->velocity-.00001f);
    row->travel=MAX(1,t);
    assert(row->travel<BZ_FLIGHT_TICKS);
    assert(count<BZ_SLOTS*BZ_FLIGHT_TICKS);
    shots[count++]=(flight_t){src,row->serial,row->team,row->kind,dst,state->units[dst].serial,state->tick+row->travel};
}

/* Locked projectiles follow the target for the time computed at launch. Only a launch consumes a shot. */
void bw_flights(void) {
    int kept=0;
    for (int i=0;i<count && !state->winner;i++) {
        flight_t f=shots[i];
        edict_t *dst=globals.edicts+f.dst,*src=globals.edicts+f.src;
        if (state->units[f.dst].serial!=f.life || !alive(dst)) continue;
        if (f.impact>state->tick) { shots[kept++]=f; continue; }
        /* A lost shooter still owns its missile. Never award the replacement its kill. */
        edict_t retired={.s.player=f.team};
        if (state->units[f.src].serial!=f.serial) src=&retired;
        sc2WeaponPresentation_t weapon;
        if (SC2_MapWeaponPresentation(plans[f.kind].id,&weapon)) SC2_WeaponDamage(src,dst,&weapon);
    }
    count=kept;
}

/* Timed barriers consume post-armor damage before health. */
static float absorb(edict_t *v,float damage) {
    float used=MIN(damage,v->unit.vitals[2].value);
    v->unit.vitals[2].value-=used;
    return damage-used;
}

void bw_combat_init(bwState_t *s) {
    state=s;
    count=0;
    sc2_level.launch=launch;
    sc2_level.absorb=absorb;
}

/* Count the entire last tick of each effect. A speed change must reach an existing move order. */
void bw_status(void) {
    for (int i=1;i<globals.num_edicts;i++) {
        edict_t *u=globals.edicts+i;
        bwUnit_t *row=state->units+i;
        if (!alive(u)) continue;
        for (int j=0;j<BZ_POWERS;j++) if (row->cooldown[j]) row->cooldown[j]--;
        if (row->barrier && !--row->barrier) SC2_UnitSetProperty(&u->unit,10,0);
        if (row->frozen && !--row->frozen) u->unit.states&=~(1u<<SC2_UNIT_PAUSED);
        if (row->boosted && !--row->boosted) {
            u->unit.speed=plans[row->kind].speed*.01f;
            SC2_UpdateUnit(u);
        }
    }
}

/* Sweep in short steps. Stop at terrain, the playfield edge or another body in the same plane. */
static bool displace(edict_t *src,edict_t *dst,bwPower_t const *a) {
    if (!dst->move.mobile) return false;
    vec2_t d=Vector2_sub(&dst->s.origin2,&src->s.origin2);
    float len=Vector2_len(&d);
    if (len<.001f) return false;
    Vector2_normalize(&d);
    bool pull=a->effect==BW_PULL;
    float range=a->power*.01f;
    if (pull) range=MIN(range,len);
    vec2_t start=dst->s.origin2;
    for (int n=1;n<=a->power;n+=9) {
        float dist=MIN(range,(n+8)*.01f)*(pull ? -1 : 1);
        vec2_t p={start.x+dist*d.x,start.y+dist*d.y};
        if (fabsf(p.x)>21 || fabsf(p.y)>10) break;
        if (!dst->move.flying && !CM_LineIsWalkableForRadius(&start,&p,dst->collision)) break;
        int j=1;
        for (;j<globals.num_edicts;j++) {
            edict_t *other=globals.edicts+j;
            if (dst==other || !alive(other) || dst->move.flying!=other->move.flying) continue;
            if (Vector2_distance(&p,&other->s.origin2)<dst->unit.radius+other->unit.radius) break;
        }
        if (j!=globals.num_edicts) break;
        dst->s.origin2=p;
        if (fabsf(dist)>=range) break;
    }
    if (Vector2_distance(&start,&dst->s.origin2)<.001f) return false;
    dst->move.path.valid=false;
    SC2_UpdateUnit(dst);
    return true;
}

/* Team, plane and usefulness are checked before committing any cost. */
static bool eligible(edict_t *u,edict_t *v,bwPower_t const *a) {
    bool ally=a->effect==BW_REPAIR || a->effect==BW_SHIELD || a->effect==BW_BOOST;
    return alive(v) && (u->s.player==v->s.player)==ally && (a->targets & (v->move.flying ? 2 : 1));
}

static bool apply(edict_t *u,edict_t *v,bwPower_t const *a) {
    bwUnit_t *row=state->units+v->s.number;
    sc2UnitState_t *unit=&v->unit;
    switch (a->effect) {
    case BW_HIT: {
        sc2WeaponPresentation_t shot={.effect_count=1,.effects[0].amount=a->power};
        SC2_WeaponDamage(u,v,&shot);
        return true;
    }
    case BW_REPAIR:
        if (unit->vitals[0].value>=unit->vitals[0].max_value) return false;
        SC2_UnitSetProperty(unit,0,unit->vitals[0].value+a->power);
        break;
    case BW_SHIELD:
        if (unit->vitals[2].value>a->power) return false;
        if (unit->vitals[2].value==a->power && row->barrier>=a->duration) return false;
        SC2_UnitSetProperty(unit,10,a->power);
        SC2_UnitSetProperty(unit,8,a->power);
        row->barrier=a->duration;
        break;
    case BW_STASIS:
        if (row->frozen>=a->duration) return false;
        unit->states|=1u<<SC2_UNIT_PAUSED;
        row->frozen=a->duration;
        break;
    case BW_PUSH: case BW_PULL: return displace(u,v,a);
    case BW_BOOST:
        if (!v->move.mobile) return false;
        unit->speed=plans[row->kind].speed*.01f*(1+a->power*.01f);
        row->boosted=a->duration;
        break;
    default: return false;
    }
    SC2_UpdateUnit(v);
    return true;
}

/* Exactly one blue caster per activation, even when the client has selected a mixed squad. */
int bw_cast(bwInput_t const *in) {
    int slot=in->target,id=1;
    if (slot<0 || slot>=BZ_POWERS) return BW_INVALID;
    while (id<globals.num_edicts && in->mask!=(1<<id)) id++;
    if (id>=globals.num_edicts) return BW_INVALID;
    edict_t *u=globals.edicts+id;
    bwUnit_t *row=state->units+id;
    bwPower_t const *a=plans[row->kind].slots+slot;
    if (!alive(u) || u->s.player!=1 || !a->effect) return BW_INVALID;
    if (row->frozen) return BW_FROZEN;
    if (row->cooldown[slot]) return BW_COOLING;
    if (u->unit.vitals[1].value+.0001f<a->cost) return BW_DRAINED;
    vec2_t center=u->s.origin2;
    if (a->aim==BW_UNIT) {
        if (in->x<=0 || in->x>=globals.num_edicts) return BW_INVALID;
        edict_t *primary=globals.edicts+in->x;
        if (!eligible(u,primary,a)) return BW_INVALID;
        center=primary->s.origin2;
    } else if (a->aim==BW_AREA) {
        center=(vec2_t){in->x*.01f,in->y*.01f};
        if (fabsf(center.x)>BW_COLS/2 || fabsf(center.y)>BW_ROWS/2) return BW_INVALID;
    }
    if (Vector2_distance(&u->s.origin2,&center)>a->reach*.01f+.0001f) return BW_RANGE;
    for (int i=1;i<globals.num_edicts;i++) {
        edict_t *v=globals.edicts+i;
        if (!eligible(u,v,a)) continue;
        if (a->blast) {
            if (Vector2_distance(&center,&v->s.origin2)>a->blast*.01f+.0001f) continue;
        } else if (i!=(a->aim==BW_UNIT ? in->x : id)) continue;
        if (apply(u,v,a)) state->affected|=1<<i;
    }
    if (!state->affected) return BW_NO_EFFECT;
    SC2_UnitSetProperty(&u->unit,4,u->unit.vitals[1].value-a->cost);
    row->cooldown[slot]=a->delay;
    return BW_OK;
}
