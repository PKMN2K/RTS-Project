/* Breakwater owns the map, economy, command policy and bot. OpenRealm owns unit simulation. */
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "battle.h"
#include "games/starcraft-2/game/g_sc2_local.h"
#include "games/starcraft-2/game/hud/hud.h"

#include "rules.h"

blueprint_t const *plans=defaults;
static animation_t const anims[]={
    {.name="Stand",.interval={0,1000}},
    {.name="Walk",.interval={1000,2000}},
    {.name="Attack",.interval={2000,2250}},
    {.name="Death",.interval={3000,3600}}
};
static bwState_t match;
static bwDesign_t design;
static bool custom;
static vec2_t relay;
static int serial, waves;
static bool transit[BZ_SLOTS]; /* Defend locally when a plain flight move ends. */
static edict_t sc2_edicts[BZ_SLOTS], sc2_waypoints[BZ_SLOTS];
static gameClient_t local;
sc2PlayerState_t sc2_players[32];
sc2Level_t sc2_level;
struct game_import gi;
struct game_export globals;
struct game_export *ge=&globals;

extern void SV_ClearWorld(void);
extern void SV_LinkEntity(edict_t *);
extern void SV_UnlinkEntity(edict_t *);
extern uint32_t SV_AreaEdicts(box2_t const *,edict_t **,uint32_t,bool (*)(edict_t const *));
extern void bw_island(bwState_t *state,bwDesign_t const *map);

/* Use a small edict pool and the shared game scheduler in this host. */
#include "games/starcraft-2/game/g_unit.h"
#include "games/starcraft-2/game/g_motion.h"

static blueprint_t const *plan(cstring_t id) {
    for (int i=0;i<BW_KINDS;i++) if (*plans[i].id && !strcmp(id,plans[i].id)) return &plans[i];
    return NULL;
}

/* Satisfy the engine catalog interface directly, without file IO, a script VM or asset lookups. */
uint32_t SC2_MapUnitLinks(cstring_t id,int kind,char (*links)[SC2_LINK_LEN],uint32_t max) {
    if (kind!=SC2_LINK_ABIL || max<2 || !plan(id)) return 0;
    strlcpy(links[0],"attack",SC2_LINK_LEN);
    strlcpy(links[1],"move",SC2_LINK_LEN);
    return plan(id)->speed ? 2 : 1;
}
uint32_t SC2_MapUnitWeapons(cstring_t id,sc2UnitWeapon_t *weapons,uint32_t max) {
    blueprint_t const *p=plan(id);
    if (!max || !p || !p->targets) return 0;
    strlcpy(weapons->link,id,sizeof(weapons->link));
    return 1;
}
uint64_t SC2_MapUnitTargetFlags(cstring_t id) {
    blueprint_t const *p=plan(id);
    return p && p->height>0 ? BZ_AIR : BZ_GROUND;
}
bool SC2_MapWeaponPresentation(cstring_t id,sc2WeaponPresentation_t *out) {
    blueprint_t const *p=plan(id);
    if (!p) return false;
    *out=(sc2WeaponPresentation_t){.range=p->reach*.01f,.period=p->delay*.1f,.effect_count=1};
    sc2DamageEffect_t *hit=out->effects;
    hit->amount=p->damage;
    if (p->blast) {
        hit->area_count=1;
        hit->areas[0]=(sc2DamageArea_t){p->blast*.01f,p->falloff*.01f};
        hit->required=1ull<<4; /* Enemies only. Apply the weapon's layer mask to splash as well. */
        hit->excluded=(p->targets&1 ? 0 : BZ_GROUND) | (p->targets&2 ? 0 : BZ_AIR);
    }
    return true;
}
bool SC2_MapUnitPresentation(cstring_t id,sc2UnitPresentation_t *out) {
    blueprint_t const *p=plan(id);
    if (!p) return false;
    *out=(sc2UnitPresentation_t){.armor=p->armor};
    return true;
}
animation_t const *G_GetAnimation(uint32_t model,cstring_t name) {
    for (int i=0;i<4;i++) if (!strcmp(anims[i].name,name)) return anims+i;
    return NULL;
}
bool SC2_HUD_CommandEnabled(edict_t const *ent,cstring_t cmd) {
    return ent && ent->inuse && SC2_UnitAlive(&ent->unit) && (ent->move.mobile || !strcmp(cmd,"attack,Execute") || !strcmp(cmd,"move,HoldPos"));
}

/* Receive actual damage events, including lethal hits. No speculative client projectiles. */
void galaxy_combat_damage(jass_t *vm,void *source,void *target,float damage,bool died) {
    edict_t *src=source,*dst=target;
    if (!died) return;
    dst->move.mobile=false;
    if (!match.units[dst->s.number].kind) match.winner=src->s.player;
    else {
        match.count[dst->s.player]--;
        match.lost[dst->s.player]|=1<<match.units[dst->s.number].kind;
        if (bw_structure(plans[match.units[dst->s.number].kind].base)) CM_BakeStaticObstacles();
        if (dst->s.player==2) match.kills++;
    }
}

static uint32_t clock_ms(void) { return match.tick*FRAMETIME; }
static bool no_footprint(edict_t const *ent) { return ent->move.flying || (ent->svflags & SVF_DEADMONSTER); }

/* CommandPoint emits a local confirmation in the standard server protocol.
 * This in-process client uses the synchronous response and has no network stream. */
static void confirm(pfWriteType_t type,void const *value) { (void)type; (void)value; }
static void local_only(edict_t *client) { (void)client; }

/* Dead slots are recycled with a serial so the client can distinguish new arrivals. */
static int spawn(int team,int kind,vec2_t pos) {
    int id;
    for (id=1;id<globals.num_edicts;id++) if (!SC2_UnitAlive(&sc2_edicts[id].unit)) break;
    if (id>=BZ_SLOTS) return 0;
    blueprint_t const *p=&plans[kind];
    edict_t *ent=&sc2_edicts[id];
    if (id<globals.num_edicts) {
        gi.UnlinkEntity(ent);
        for (int k=1;k<globals.num_edicts;k++)
            if (sc2_edicts[k].order.target==id) sc2_edicts[k].order.target=0;
    } else globals.num_edicts++;
    /* Flyers have a physical radius in their own plane, but no ground footprint. */
    bool flying=p->height>0;
    uint64_t excluded=(p->targets&1 ? 0 : BZ_GROUND) | (p->targets&2 ? 0 : BZ_AIR);
    *ent=(edict_t){.inuse=true,.collision=flying ? 0 : p->radius,.move.mobile=p->speed>0,
        .move.flying=flying,.excluded_targets=excluded,.svflags=p->speed ? SVF_MONSTER : 0};
    ent->s.number=id;
    ent->s.player=team;
    ent->s.origin2=pos;
    ent->s.radius=p->radius;
    ent->s.angle=team==1 ? 0 : M_PI;
    ent->s.model=kind+1;
    sc2MapObject_t obj={.id=id,.radius=p->radius};
    strlcpy(obj.name,p->id,sizeof(obj.name));
    obj.unit_properties[0]=obj.unit_properties[2]=p->hp;
    obj.unit_properties[4]=obj.unit_properties[6]=p->energy;
    obj.unit_properties[7]=p->regen;
    obj.unit_properties[19]=p->height*.01f;
    obj.unit_properties[20]=p->speed*.01f;
    SC2_UnitInit(ent,&obj);
    SC2_UnitChanged(ent);
    SC2_StopUnit(ent);
    match.units[id]=(bwUnit_t){.serial=++serial,.kind=kind,.team=team,.max_hp=p->hp};
    if (kind) match.count[team]++;
    return id;
}

/* The same selection checks, point/target commands and order logic drive both sides. */
static bool send_order(int id,bwInput_t const *in,vec2_t point) {
    edict_t *cl=sc2_edicts,*u=sc2_edicts+id;
    local.ps.number=u->s.player;
    SC2_UnitSelect(u,u->s.player,true);
    SC2_CancelCommand(cl);
    bool issued=true;
    if (in->op==BW_TARGET) issued=SC2_CommandTarget(cl,in->target);
    else if (in->op==BW_HOLD) SC2_CommandButton(cl,"move,HoldPos");
    else {
        SC2_CommandButton(cl,in->op==BW_MOVE ? "move,Move" : "attack,Execute");
        SC2_CommandPoint(cl,&point);
    }
    SC2_UnitSelect(u,u->s.player,false);
    local.ps.number=1;
    if (issued) transit[id]=u->move.flying && in->op==BW_MOVE;
    return issued;
}

/* Deploy a formation around the rally point instead of piling up on one cell. */
static void group_order(int team,bwInput_t const *in) {
    int ids[2][BZ_LIMIT],counts[2]={0};
    for (int i=3;i<globals.num_edicts;i++) {
        edict_t *u=sc2_edicts+i;
        if ((in->mask & (1<<i)) && u->move.mobile && u->s.player==team && SC2_UnitAlive(&u->unit)) {
            int layer=u->move.flying;
            ids[layer][counts[layer]++]=i;
        }
    }
    if (!(counts[0]+counts[1]) || (in->op==BW_TARGET && (in->target<=0 || in->target>=globals.num_edicts ||
        sc2_edicts[in->target].s.player==team || !SC2_UnitAlive(&sc2_edicts[in->target].unit)))) {
        match.result=BW_INVALID;
        return;
    }
    int issued=0;
    for (int layer=0;layer<2;layer++) {
        int n=counts[layer];
        if (!n) continue;
        int cols=n>9 ? 4 : n>4 ? 3 : n>1 ? 2 : 1, rows=(n+cols-1)/cols;
        float spacing=layer ? 2.9f : 1.78f;
        vec2_t center={in->x*.01f,in->y*.01f};
        if (layer && n==2) {
            /* Keep a pair abreast along its direction of travel. */
            vec2_t a=sc2_edicts[ids[layer][0]].s.origin2,b=sc2_edicts[ids[layer][1]].s.origin2;
            if (fabsf(2*center.x-a.x-b.x)>fabsf(2*center.y-a.y-b.y)) { cols=1; rows=2; }
            if (cols==1 ? a.y>b.y : a.x>b.x) {
                int swap=ids[layer][0];
                ids[layer][0]=ids[layer][1];
                ids[layer][1]=swap;
            }
        }
        if (layer) {
            /* Move the whole formation inward so edge slots remain distinct. */
            float x=21-.5f*spacing*(cols-1),y=10-.5f*spacing*(rows-1);
            center.x=fminf(x,fmaxf(-x,center.x));
            center.y=fminf(y,fmaxf(-y,center.y));
        }
        for (int i=0;i<n;i++) {
            vec2_t pos={center.x+spacing*(i%cols-.5f*(cols-1)),center.y+spacing*(i/cols-.5f*(rows-1))};
            if (send_order(ids[layer][i],in,pos)) issued++;
        }
    }
    if (!issued) match.result=BW_NO_WEAPON;
}

static void update_income(void);

static void init_match(void) {
    serial=waves=0;
    plans=custom ? design.types : defaults;
    match=(bwState_t){.credits=BZ_START_ALLOY,.wave=BZ_FIRST_WAVE};
    local=(gameClient_t){.ps.number=1};
    memset(sc2_edicts,0,sizeof(sc2_edicts));
    memset(transit,0,sizeof(transit));
    memset(sc2_waypoints,0,sizeof(sc2_waypoints));
    memset(&sc2_level,0,sizeof(sc2_level));
    bw_combat_init(&match);
    sc2_edicts[0].client=&local;
    globals.num_edicts=1;
    gi.ClearWorld();
    relay=(vec2_t){0};
    if (custom) {
        if (design.waves_off) match.wave=0;
        for (int i=0;i<design.used;i++) {
            bwActor_t a=design.actors[i];
            vec2_t p={a.x+.5f-BW_COLS/2,a.y+.5f-BW_ROWS/2};
            if (i==0) relay=p;
            else spawn(a.team,a.kind,p);
        }
        bw_island(&match,&design);
    } else {
        spawn(1,0,(vec2_t){-17.5f,0});
        spawn(2,0,(vec2_t){17.5f,0});
        bw_island(&match,NULL);
        spawn(1,1,(vec2_t){-12.1f,-2.2f});
        spawn(1,1,(vec2_t){-11.5f,0});
        spawn(1,1,(vec2_t){-12.1f,2.2f});
        spawn(1,2,(vec2_t){-14.1f,0});
        spawn(2,1,(vec2_t){12,-1.5f});
        spawn(2,1,(vec2_t){12,1.5f});
        spawn(2,2,(vec2_t){14,0});
        spawn(1,BW_KESTREL,(vec2_t){-14.1f,-2.25f});
        spawn(2,BW_KESTREL,(vec2_t){14,-2.25f});
    }
    update_income();
    /* The batteries and all starting vehicles defend their initial positions. */
    for (int i=1;i<globals.num_edicts;i++) send_order(i,&(bwInput_t){.op=BW_HOLD},(vec2_t){0});
}

/* Use a surviving producer of the requested type. A destroyed last factory stops new orders. */
static int producer(int team,int kind) {
    int type=plans[kind].producer;
    if (type==BW_CORE) return team;
    for (int i=3;i<globals.num_edicts;i++) {
        bwUnit_t u=match.units[i];
        if (u.team==team && u.kind==type && SC2_UnitAlive(&sc2_edicts[i].unit)) return i;
    }
    return 0;
}

static void production(int kind) {
    if (kind<1 || kind>=BW_KINDS || !plans[kind].speed || plans[kind].producer<0) match.result=BW_INVALID;
    else if (!producer(1,kind)) match.result=BW_NO_PRODUCER;
    else if (match.queued==BZ_QUEUE) match.result=BW_FULL;
    else if (match.count[1]+match.queued>=BZ_LIMIT) match.result=BW_CAP;
    else if (match.credits<plans[kind].cost) match.result=BW_CREDIT;
    else {
        match.credits-=plans[kind].cost;
        if (!match.queued) match.left=plans[kind].ticks;
        match.queue[match.queued++]=kind;
    }
}

static void mirror(int i) {
    bwUnit_t *v=&match.units[i];
    edict_t *u=&sc2_edicts[i];
    v->x=u->s.origin.x;
    v->y=u->s.origin.y;
    v->angle=u->s.angle;
    v->altitude=u->s.origin.z;
    v->moving=u->move.moving && !v->frozen;
    v->energy=(int)floorf(u->unit.vitals[1].value+.0001f);
    v->shield=(int)ceilf(u->unit.vitals[2].value);
    v->hp=(int)ceilf(u->unit.vitals[0].value);
}

/* Use identical collision and terrain checks for map reinforcements and normal production. */
static int find_slot(int kind,vec2_t base,float minimum,vec2_t *slot) {
    float best=1e9f;
    bool air=plans[kind].height>0;
    for (int y=1;y<BW_ROWS-1;y++) for (int x=1;x<BW_COLS-1;x++) {
        vec2_t p={x+.5f-BW_COLS/2,y+.5f-BW_ROWS/2};
        float d=Vector2_distance(&p,&base);
        if (d<minimum || d>=best || d>8.f) continue;
        if (!air && !CM_PointIsPathableForRadius(&p,plans[kind].radius)) continue;
        int i=1;
        for (;i<globals.num_edicts;i++) {
            edict_t *u=sc2_edicts+i;
            if (u->move.flying!=air || !SC2_UnitAlive(&u->unit)) continue;
            if (Vector2_distance(&p,&u->s.origin2)<u->unit.radius+plans[kind].radius) break;
        }
        if (i==globals.num_edicts) { best=d; *slot=p; }
    }
    return best<=8.f;
}

static vec2_t cell_center(int cell) {
    return (vec2_t){cell%BW_COLS+.5f-BW_COLS/2,cell/BW_COLS+.5f-BW_ROWS/2};
}

int bw_deploy(int team,int kind,int cell) {
    vec2_t p;
    if (match.count[team]+(team==1 ? match.queued : 0)>=BZ_LIMIT ||
        !find_slot(kind,cell_center(cell),0,&p)) return 0;
    int id=spawn(team,kind,p);
    if (id) {
        send_order(id,&(bwInput_t){.op=BW_HOLD},(vec2_t){0});
        mirror(id);
        update_income();
    }
    return id;
}

void bw_advance(int team,int cell) {
    vec2_t p=cell_center(cell);
    group_order(team,&(bwInput_t){.op=BW_ADVANCE,.mask=0x7ffffff8,.x=lroundf(p.x*100),.y=lroundf(p.y*100)});
    match.result=BW_OK; /* An empty scripted group is a no-op. */
}

static vec2_t launch_point(int team,int kind,int source) {
    if (custom) {
        vec2_t slot=sc2_edicts[source].s.origin2;
        find_slot(kind,slot,2.8f,&slot);
        return slot;
    }
    float sign=team==1 ? -1.f : 1.f, best=-100.f;
    vec2_t chosen={0};
    for (int col=0;col<4;col++) for (int row=0;row<5;row++) {
        vec2_t p={sign*(14.25f-col*1.8f),(((serial+row)%5)-2)*1.7f};
        float clearance=100.f;
        for (int i=1;i<globals.num_edicts;i++) {
            edict_t *u=sc2_edicts+i;
            if (!SC2_UnitAlive(&u->unit) || u->move.flying!=(plans[kind].height>0)) continue;
            clearance=fminf(clearance,Vector2_distance(&p,&u->s.origin2)-u->unit.radius-plans[kind].radius);
        }
        if (clearance>=0) return p;
        if (clearance>best) { chosen=p; best=clearance; }
    }
    return chosen;
}

static int reinforce(int team,int kind) {
    int source=producer(team,kind);
    if (!source) return 0;
    vec2_t p=launch_point(team,kind,source);
    if (custom && Vector2_distance(&p,&sc2_edicts[source].s.origin2)<1) return 0;
    int id=spawn(team,kind,p);
    if (id) send_order(id,&(bwInput_t){.op=BW_HOLD},(vec2_t){0});
    return id;
}

/* Every 24 seconds the opponent sends a group through the relay. Pressure grows to a fixed cap. */
static void run_bot(void) {
    if (--match.wave) return;
    waves++;
    int size=MIN(6,2+waves/2);
    for (int i=0;i<size && match.count[2]<BZ_LIMIT;i++) reinforce(2,i%3==2 ? BW_KESTREL : i%3==1 ? BW_BREAKER : BW_SKIFF);
    vec2_t goal=sc2_edicts[1].s.origin2;
    group_order(2,&(bwInput_t){.op=BW_ADVANCE,.mask=0x7ffffff8,.x=lroundf(goal.x*100),.y=lroundf(goal.y*100)});
    match.wave=BZ_INTERVAL;
}

static void update_relay(void) {
    int sides=0;
    for (int i=3;i<globals.num_edicts;i++) {
        edict_t *u=sc2_edicts+i;
        if (u->move.mobile && !u->move.flying && SC2_UnitAlive(&u->unit) && Vector2_distance(&u->s.origin2,&relay)<=BZ_RADIUS) sides|=u->s.player;
    }
    if (sides==1 && match.power<BZ_CAPTURE) match.power++;
    if (sides==2 && match.power>-BZ_CAPTURE) match.power--;
    if (!match.power) match.held=0;
    if (match.power==BZ_CAPTURE) match.held=1;
    if (match.power==-BZ_CAPTURE) match.held=2;
    update_income();
    if (match.tick%10==0) bw_credit(&match,match.income);
}

static void update_income(void) {
    match.income=BZ_BASE_ALLOY+(match.held==1 ? BZ_BONUS_ALLOY : 0);
    for (int i=1;i<globals.num_edicts;i++) {
        if (match.units[i].team==1 && SC2_UnitAlive(&sc2_edicts[i].unit))
            match.income+=plans[match.units[i].kind].income;
    }
}

/* Aircraft share airspace without pushing ground units or blocking terrain routing. */
static void air_shift(edict_t *u,float x,float y) {
    u->s.origin2.x=fminf(21,fmaxf(-21,u->s.origin2.x+x));
    u->s.origin2.y=fminf(10,fmaxf(-10,u->s.origin2.y+y));
    SC2_LinkUnit(u);
}

static void separate_aircraft(void) {
    for (int i=3;i<globals.num_edicts;i++) {
        edict_t *a=sc2_edicts+i;
        if (!a->move.flying || !SC2_UnitAlive(&a->unit)) continue;
        if (transit[i] && !a->move.moving) send_order(i,&(bwInput_t){.op=BW_HOLD},(vec2_t){0});
        for (int j=3;j<i;j++) {
            edict_t *b=sc2_edicts+j;
            if (!b->move.flying || !SC2_UnitAlive(&b->unit)) continue;
            vec2_t d=Vector2_sub(&a->s.origin2,&b->s.origin2);
            float distance=Vector2_len(&d);
            float push=(a->unit.radius+b->unit.radius-distance)*.5f;
            if (push<=0) continue;
            if (distance<.001f) d=(vec2_t){1,0};
            else Vector2_normalize(&d);
            air_shift(a,d.x*push,d.y*push);
            air_shift(b,-d.x*push,-d.y*push);
        }
    }
}

/* One server tick. Match-specific logic wraps the same unit scheduler used in the upstream engine. */
static void run_frame(void) {
    match.tick++;
    if (match.queued && --match.left==0) {
        if (!reinforce(1,match.queue[0])) bw_credit(&match,plans[match.queue[0]].cost);
        else match.trained=match.queue[0];
        match.queued--;
        memmove(match.queue,match.queue+1,match.queued*sizeof(int));
        match.left=match.queued ? plans[match.queue[0]].ticks : 0;
    }
    if (match.wave) run_bot();
    bw_flights();
    if (match.winner) return;
    SC2_StepUnits();
    bw_status();
    separate_aircraft();
    update_relay();
}

void bw_shutdown(void) { CM_SetupPathMap(0,0,NULL); }

bwState_t const *bw_dispatch(bwInput_t const *in) {
    match.result=BW_OK;
    match.affected=0;
    match.messages=0;
    for (int i=1;i<globals.num_edicts;i++) match.units[i].victim=match.units[i].travel=0;
    if ((in->op>=BW_BEGIN && in->op<=BW_PLACE) || in->op==BW_DEFINE || in->op==BW_PROPERTY || in->op==BW_POWER ||
        (in->op>=BW_RULE && in->op<=BW_MISSION)) {
        match.result=bw_edit(in);
        return &match;
    }
    if (in->op==BW_PLAY && (match.result=bw_commit(&design))!=BW_OK) return &match;
    if (in->op==BW_RESET || in->op==BW_PLAY || !globals.edicts) {
        custom=in->op==BW_PLAY;
        gi=(struct game_import){.GetTime=clock_ms,.LinkEntity=SV_LinkEntity,.UnlinkEntity=SV_UnlinkEntity,
            .BoxEdicts=SV_AreaEdicts,.ClearWorld=SV_ClearWorld,.Write=confirm,.unicast=local_only};
        globals=(struct game_export){.edicts=sc2_edicts,.edict_size=sizeof(edict_t),.max_clients=1,.max_edicts=BZ_SLOTS,
            .Init=init_match,.RunFrame=run_frame,.Shutdown=bw_shutdown,.GetWorldBounds=CM_GetWorldBounds,
            .PathingEntityIsIgnored=no_footprint};
        ge->Init();
    } else if (!match.winner) {
        switch (in->op) {
        case BW_STEP: ge->RunFrame(); break;
        case BW_CAST:
            match.result=bw_cast(in);
            if (match.result==BW_OK) update_income();
            break;
        case BW_TRAIN: production(in->target); break;
        case BW_CANCEL:
            if (match.queued) bw_credit(&match,plans[match.queue[--match.queued]].cost);
            if (!match.queued) match.left=0;
            break;
        case BW_MOVE: case BW_ADVANCE: case BW_TARGET: case BW_HOLD: group_order(1,in); break;
        case BW_MAP: break;
        default: match.result=BW_INVALID;
        }
    }
    for (int i=1;i<globals.num_edicts;i++) mirror(i);
    if (custom && !match.winner && (in->op==BW_PLAY || in->op==BW_STEP)) bw_triggers(&match,&design);
    return &match;
}
