/* A pending editor map is isolated from the running skirmish until all records validate. */
#include "rules.h"
#include <string.h>
#include <stddef.h>
#include <stdio.h>

/* Starter templates. Relay is a map objective and has no combat definition. */
#define BZ_LOADOUT .velocity=1600,.falloff=50,.energy=100,.regen=5
blueprint_t const defaults[BW_KINDS]={
    [BW_CORE]={"Core",0,860,2,0,0,17,600,9,3,0,0,-1,0,2,1.9f,BZ_LOADOUT},
    [BW_SKIFF]={"Skiff",1,110,0,420,0,13,480,7,3,60,30,0,0,1,.61f,BZ_LOADOUT},
    [BW_BREAKER]={"Breaker",2,205,2,285,0,33,630,14,1,110,55,0,0,1,.78f,BZ_LOADOUT},
    [BW_KESTREL]={"Kestrel",3,100,0,630,345,14,530,8,3,95,45,0,0,1,1.25f,BZ_LOADOUT},
    [BW_RELAY]={.radius=2.25f,.footprint=2},
    [BW_OUTPOST]={"Outpost",5,320,2,0,0,18,650,10,3,0,0,-1,0,1,1.1f,BZ_LOADOUT},
};
#define BZ_FIELD(key,low,high) {#key,offsetof(blueprint_t,key),low,high}
bwField_t const fields[]={
    BZ_FIELD(hp,1,50000),
    BZ_FIELD(armor,0,500),
    BZ_FIELD(speed,0,1200),
    BZ_FIELD(height,0,600),
    BZ_FIELD(damage,1,5000),
    BZ_FIELD(reach,100,BZ_FARTHEST),
    BZ_FIELD(delay,1,600),
    BZ_FIELD(targets,0,3),
    BZ_FIELD(cost,0,9999),
    BZ_FIELD(ticks,0,6000),
    BZ_FIELD(producer,-1,BW_KINDS-1),
    BZ_FIELD(income,0,100),
    BZ_FIELD(footprint,1,2),
    BZ_FIELD(shot,BW_RAY,BW_ROCKET),
    BZ_FIELD(velocity,BZ_SLOWEST,6000),
    BZ_FIELD(blast,0,1200),
    BZ_FIELD(falloff,1,100),
    BZ_FIELD(tint,0,7),
    BZ_FIELD(energy,0,1000),
    BZ_FIELD(regen,0,100),
};
#define BZ_POWER(key,low,high) {#key,offsetof(bwPower_t,key),low,high}
bwField_t const power_fields[]={
    BZ_POWER(effect,BW_HIT,BW_BOOST),
    BZ_POWER(power,1,5000),
    BZ_POWER(reach,100,BZ_FARTHEST),
    BZ_POWER(delay,1,1200),
    BZ_POWER(blast,0,1200),
    BZ_POWER(duration,1,600),
    BZ_POWER(cost,0,1000),
    BZ_POWER(targets,1,3),
    BZ_POWER(aim,BW_UNIT,BW_SELF),
    BZ_POWER(tint,0,7),
};
#undef BZ_FIELD
#undef BZ_POWER
int const bw_power_fields=sizeof(power_fields)/sizeof(power_fields[0]);
int const bw_fields=sizeof(fields)/sizeof(fields[0]);
static bwDesign_t draft;

/* A broken command poisons the draft so ignoring an error cannot start a partially loaded map. */
static int reject(void) { draft.bad=1; return BW_INVALID; }

int bw_edit(bwInput_t const *in) {
    if (in->op==BW_BEGIN) {
        draft=(bwDesign_t){.used=3};
        memcpy(draft.types,defaults,sizeof(defaults));
        return BW_OK;
    }
    int x=in->x,y=in->y,t=in->mask,k=in->target;
    if (draft.bad || !draft.used) return reject();
    if (in->op>=BW_RULE && in->op<=BW_MISSION) return bw_add_term(&draft,in) ? BW_OK : reject();
    if (in->op==BW_DEFINE) {
        if (t<0 || t>=BW_KINDS || k<0 || k>=BW_STANDARD || k==BW_RELAY) return reject();
        if (t<BW_STANDARD && t!=k) return reject();
        blueprint_t *p=draft.types+t;
        *p=defaults[k];
        if (t>=BW_STANDARD) snprintf(p->id,sizeof(p->id),"Custom%d",t);
        return BW_OK;
    }
    if (in->op==BW_POWER) {
        if (t<0 || t>=BW_KINDS || !*draft.types[t].id || k<0 || k>=BZ_POWERS) return reject();
        if (x<0 || x>=bw_power_fields || y<power_fields[x].low || y>power_fields[x].high) return reject();
        *(int *)((char *)&draft.types[t].slots[k]+power_fields[x].offset)=y;
        return BW_OK;
    }
    if (in->op==BW_PROPERTY) {
        if (t<0 || t>=BW_KINDS || !*draft.types[t].id || k<0 || k>=bw_fields) return reject();
        if (x<fields[k].low || x>fields[k].high) return reject();
        *(int *)((char *)&draft.types[t]+fields[k].offset)=x;
        return BW_OK;
    }
    if (x<0 || y<0 || x>=BW_COLS || y>=BW_ROWS) return reject();
    if (in->op==BW_PAINT) {
        if (t<1 || t>BW_COLS-x || k<0 || k>5) return reject();
        memset(draft.tiles[y]+x,k,t);
        return BW_OK;
    }
    if (in->op!=BW_PLACE || k<0 || k>=BW_KINDS || (k!=BW_RELAY && !*draft.types[k].id) ||
        t<0 || t>2 || (t==0)!=(k==4)) return reject();
    if (k==0 || k==4) {
        if (draft.present[t]) return reject();
        draft.present[t]=1;
        draft.actors[t]=(bwActor_t){t,k,x,y};
    } else {
        if (draft.used>=BZ_SLOTS || draft.count[t]>=BZ_LIMIT) return reject();
        draft.count[t]++;
        draft.actors[draft.used++]=(bwActor_t){t,k,x,y};
    }
    return BW_OK;
}

/* Validate references after the whole table arrives, including producers with a higher ID. */
static int valid_types(void) {
    for (int k=0;k<BW_KINDS;k++) {
        blueprint_t *p=draft.types+k;
        if (!*p->id) continue;
        for (int j=0;j<BZ_POWERS;j++) {
            bwPower_t const *a=p->slots+j;
            if (!a->effect) {
                if (a->power || a->reach || a->delay || a->blast || a->duration || a->cost ||
                    a->targets || a->aim || a->tint) return 0;
                continue;
            }
            for (int i=0;i<bw_power_fields;i++) {
                bwField_t f=power_fields[i];
                int v=*(int const *)((char const *)a+f.offset);
                if (v<f.low || v>f.high) return 0;
            }
            if (a->cost>p->energy || (a->aim==BW_AREA && !a->blast)) return 0;
            if (a->aim==BW_SELF && !a->blast && a->effect!=BW_REPAIR && a->effect!=BW_SHIELD &&
                a->effect!=BW_BOOST) return 0;
            if (a->effect==BW_BOOST && a->power>300) return 0;
            if ((a->effect==BW_PULL || a->effect==BW_PUSH) && a->power>1200) return 0;
        }
        if (bw_structure(p->base)) {
            if (p->speed || p->height || p->ticks || p->cost || p->producer!=-1) return 0;
            p->radius=defaults[p->footprint==2 ? BW_CORE : BW_OUTPOST].radius;
        } else {
            if (p->speed<25 || !p->ticks || p->income || p->footprint!=1 || (p->height && p->height<100)) return 0;
            if (p->producer>=0) {
                blueprint_t const *b=draft.types+p->producer;
                if (!*b->id || !bw_structure(b->base)) return 0;
            }
            p->radius=defaults[p->height ? BW_KESTREL : p->base==BW_BREAKER ? BW_BREAKER : BW_SKIFF].radius;
        }
    }
    return 1;
}

/* Require clear starting footprints, even when the caller bypasses the editor UI. */
int bw_commit(bwDesign_t *design) {
    if (draft.bad || !valid_types() || !bw_valid_rules(&draft) || !draft.present[0] || !draft.present[1] || !draft.present[2]) return BW_INVALID;
    for (int i=0;i<draft.used;i++) {
        bwActor_t a=draft.actors[i];
        blueprint_t const *p=draft.types+a.kind;
        int r=p->footprint;
        if (a.x<r || a.x>=BW_COLS-r || a.y<r || a.y>=BW_ROWS-r) return BW_INVALID;
        if (!p->height) {
            for (int y=a.y-r;y<=a.y+r;y++) for (int x=a.x-r;x<=a.x+r;x++) {
                int tile=draft.tiles[y][x];
                if (tile==0 || tile==4) return BW_INVALID;
            }
        }
        for (int j=0;j<i;j++) {
            bwActor_t b=draft.actors[j];
            blueprint_t const *q=draft.types+b.kind;
            if (!!p->height!=!!q->height) continue;
            float d=p->radius+q->radius;
            int x=a.x-b.x,y=a.y-b.y;
            if (x*x+y*y<d*d) return BW_INVALID;
        }
    }
    *design=draft;
    return BW_OK;
}
