#ifndef WC3_EDITOR_SPELLS_H
#define WC3_EDITOR_SPELLS_H
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Map-local authoring format. Bytes only, no compiler-dependent pointers or enums. */
#define ORE_MEMBER "openrealm.spells"
#define ORE_SLOTS 4  /* Command buttons. */
#define ORE_STEPS 5  /* Independent effect rows per spell. */
enum { ORE_OFF, ORE_HERO, ORE_RANGED, ORE_MELEE, ORE_WORKER, ORE_ANY_CASTER };
enum { ORE_UNIT, ORE_POINT, ORE_SELF };
enum { ORE_INSTANT, ORE_HOMING, ORE_ARC, ORE_LINE };
enum { ORE_EMPTY, ORE_DAMAGE, ORE_HEAL, ORE_STUN, ORE_BURN, ORE_RESTORE };
enum { ORE_PRIMARY, ORE_CASTER, ORE_RADIUS, ORE_CHAIN };
enum { ORE_ENEMY, ORE_ALLY, ORE_EITHER };
enum { ORE_BOTH, ORE_GROUND, ORE_AIR };
enum { ORE_ALWAYS, ORE_HURT, ORE_BELOW_HALF, ORE_FULL_HP, ORE_HAS_MANA,
       ORE_LOW_MANA, ORE_STUNNED, ORE_IS_HERO, ORE_NOT_HERO };
typedef struct {
    uint8_t kind, scope, relation, power, radius, delay, repeat, interval, limit, condition;
} oreStep_t;
typedef struct {
    char name[24];
    uint8_t bind, aim, relation, delivery, cost, cooldown, range, speed, arc, art, layer;
    oreStep_t step[ORE_STEPS];
} oreSpell_t;
/* The button owns name, icon, tooltip, grant and command slot. Each other
 * column is an independent pool. Its index is a record, never a link chain. */
enum { ORE_CAST, ORE_TARGET, ORE_EFFECTS, ORE_VISUAL, ORE_MODULES };
typedef struct { uint8_t missile, impact; } oreLook_t;
typedef struct {
    uint8_t ref[ORE_MODULES];
    oreLook_t look;
    char tip[64]; /* Empty requests the automatic command card description. */
} oreNode_t;
/* A graph lives with its effect list. Bit 5 represents the impact source.
 * Positions use four-pixel units. Zero coordinates select automatic layout. */
enum { ORE_ROOT=1<<ORE_STEPS, ORE_ICON=0, ORE_SHOT, ORE_HIT, ORE_MEDIA };
typedef struct {
    uint8_t wired, prev[ORE_STEPS], x[ORE_STEPS+1], y[ORE_STEPS+1];
} oreGraph_t;
typedef struct {
    uint16_t start[ORE_STEPS]; /* Tenths after impact, including parent pulses. */
    uint8_t order[ORE_STEPS], count;
} orePlan_t;
/* Store only archive-relative references. The editor keeps file bytes out of undo snapshots. */
#define ORE_PREFIX "OpenRealm\\FX\\"
typedef struct { char file[28], name[32]; } oreMedia_t;
typedef struct {
    char version[4];
    oreSpell_t spell[ORE_SLOTS];
    oreNode_t node[ORE_SLOTS];
    oreGraph_t graph[ORE_SLOTS];
    oreMedia_t media[ORE_SLOTS][ORE_MEDIA];
} oreBook_t;
enum { ORE_V1_SIZE=offsetof(oreBook_t,node), ORE_V2_SIZE=offsetof(oreBook_t,graph) };
_Static_assert(ORE_V1_SIZE==344 && ORE_V2_SIZE==624 && sizeof(oreBook_t)==1416,"Spell map layout changed");

static inline bool ore_modular(const oreBook_t *b) { return !memcmp(b->version,"OSP3",4); }
static inline size_t ore_size(const oreBook_t *b) {
    if (ore_modular(b)) return sizeof(*b);
    if (!memcmp(b->version,"OSP2",4)) return ORE_V2_SIZE;
    return !memcmp(b->version,"OSP1",4) ? ORE_V1_SIZE : 0;
}
static inline bool ore_present(const oreBook_t *b) { return ore_size(b)>0; }

/* Only generated member names can travel from a map to the renderer. */
static inline bool ore_filename(const char *path, bool model) {
    size_t n=sizeof(ORE_PREFIX)-1;
    if (strncmp(path,ORE_PREFIX,n) || strspn(path+n,"0123456789abcdef")!=8) return false;
    const char *suffix=path+n+8;
    return model ? !strcmp(suffix,".mdx") : !strcmp(suffix,".tga");
}

static inline bool ore_media_valid(const oreMedia_t *m, int kind) {
    if (!memchr(m->file,0,sizeof(m->file)) || !memchr(m->name,0,sizeof(m->name))) return false;
    for (const char *s=m->name;*s;s++) if (*s<32 || *s>126) return false;
    return *m->file ? *m->name && ore_filename(m->file,kind!=ORE_ICON) : !*m->name;
}

/* Resolve a DAG to stable deadlines. Multiple incoming edges wait for the
 * latest predecessor. A failed target condition still completes its pulse. */
static inline const char *ore_plan(const oreSpell_t *s, const oreGraph_t *g, orePlan_t *plan) {
    *plan=(orePlan_t){0};
    unsigned active=0, done=ORE_ROOT;
    if (g->wired>1) return "Invalid wiring mode.";
    for (int i=0;i<ORE_STEPS;i++) {
        if (s->step[i].kind) active|=1u<<i;
        else if (g->prev[i]) return "Remove wires to empty effects.";
    }
    for (int i=0;i<ORE_STEPS;i++) {
        if (!(active&(1u<<i))) continue;
        unsigned in=g->wired ? g->prev[i] : ORE_ROOT;
        if (!in) return "Connect each effect to Impact or another effect.";
        if ((in & ~(active|ORE_ROOT)) || ((in&ORE_ROOT) && in!=ORE_ROOT)) return "Invalid effect connection.";
    }
    while (active) {
        int i=0;
        for (;i<ORE_STEPS;i++)
            if ((active&(1u<<i)) && (!g->wired || !(g->prev[i]&~done))) break;
        if (i==ORE_STEPS) return "That wire creates a loop. Use Pulses to repeat an effect.";
        unsigned start=0;
        for (int j=0;g->wired && j<ORE_STEPS;j++) {
            if (!(g->prev[i]&(1u<<j))) continue;
            const oreStep_t *e=&s->step[j];
            unsigned finish=plan->start[j]+(e->repeat ? e->repeat-1 : 0)*e->interval;
            if (finish>start) start=finish;
        }
        plan->start[i]=start+s->step[i].delay;
        plan->order[plan->count++]=i;
        done|=1u<<i;
        active&=~(1u<<i);
    }
    return NULL;
}

/* Reject mismatched tags and lengths, including truncated node tables. */
static inline bool ore_decode(oreBook_t *out, const void *data, size_t length) {
    if (!data || (length!=ORE_V1_SIZE && length!=ORE_V2_SIZE && length!=sizeof(*out))) return false;
    oreBook_t b={0};
    memcpy(&b,data,length);
    if (!ore_present(&b) || ore_size(&b)!=length) return false;
    *out=b;
    return true;
}

/* Original maps paired two fire icons with the same missile. */
static inline oreLook_t ore_style(uint8_t icon) {
    return (oreLook_t){.missile=icon ? icon-1 : 0,.impact=icon};
}

/* Keep untouched scenarios byte-identical. Expand only a draft or a runtime copy. */
static inline void ore_upgrade(oreBook_t *b) {
    if (ore_modular(b)) return;
    bool v2=ore_size(b)==ORE_V2_SIZE;
    memcpy(b->version,"OSP3",4);
    memset(b->graph,0,sizeof(b->graph));
    memset(b->media,0,sizeof(b->media));
    if (v2) return;
    for (int i=0;i<ORE_SLOTS;i++) {
        b->node[i]=(oreNode_t){.look=ore_style(b->spell[i].art)};
        memset(b->node[i].ref,i,ORE_MODULES);
    }
}

static inline oreLook_t ore_look(const oreBook_t *b, int slot) {
    return b->node[b->node[slot].ref[ORE_VISUAL]].look;
}

/* One field ownership list for resolving, copying and applying templates. */
static inline void ore_fields(oreSpell_t *to, const oreSpell_t *from, int part) {
    if (to==from) return;
    if (part==ORE_CAST) {
        to->cost=from->cost;
        to->cooldown=from->cooldown;
        to->range=from->range;
        to->delivery=from->delivery;
        to->speed=from->speed;
        to->arc=from->arc;
    } else if (part==ORE_TARGET) {
        to->aim=from->aim;
        to->relation=from->relation;
        to->layer=from->layer;
    } else if (part==ORE_EFFECTS) memcpy(to->step,from->step,sizeof(to->step));
}

/* Resolve a validated modular graph once when installing a command. */
static inline oreSpell_t ore_resolve(const oreBook_t *b, int slot) {
    oreSpell_t result=b->spell[slot];
    for (int p=0;p<ORE_VISUAL;p++) ore_fields(&result,&b->spell[b->node[slot].ref[p]],p);
    return result;
}

static inline int ore_users(const oreBook_t *b, int id, int part) {
    int mask=0;
    for (int i=0;i<ORE_SLOTS;i++)
        if (b->node[i].ref[part]==id) mask|=1<<i;
    return mask;
}

static inline void ore_link(oreBook_t *b, int dst, int src, int part) {
    int old=b->node[dst].ref[part];
    b->node[dst].ref[part]=b->node[src].ref[part];
    if (part==ORE_VISUAL && !ore_users(b,old,part)) {
        b->media[old][ORE_SHOT]=(oreMedia_t){0};
        b->media[old][ORE_HIT]=(oreMedia_t){0};
    }
}

/* With four slots and four records there is always a free record when a
 * shared node splits. Taking a copy cannot alter the other users. */
static inline void ore_copy(oreBook_t *b, int dst, int src, int part) {
    int id=b->node[dst].ref[part], from=b->node[src].ref[part];
    if (ore_users(b,id,part)!=(1<<dst)) {
        for (id=0;id<ORE_SLOTS;id++)
            if (!ore_users(b,id,part)) break;
        b->node[dst].ref[part]=id;
    }
    if (part==ORE_EFFECTS) b->graph[id]=b->graph[from];
    if (part==ORE_VISUAL) {
        b->node[id].look=b->node[from].look;
        b->media[id][ORE_SHOT]=b->media[from][ORE_SHOT];
        b->media[id][ORE_HIT]=b->media[from][ORE_HIT];
    }
    else ore_fields(&b->spell[id],&b->spell[from],part);
}

#define ORE_NAME_CHARS "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_"
#define ORE_TIP_CHARS ORE_NAME_CHARS ".,!?%+()/:'"

/* Check every stored record, including unreferenced and disabled ones, before
 * following a single reference. Then validate each assembled ability. */
static inline const char *ore_problem(const oreBook_t *book, int *bad) {
    *bad=0;
    if (!ore_present(book)) {
        const oreBook_t empty={0};
        return !memcmp(book,&empty,sizeof(empty)) ? NULL : "Unknown spell format.";
    }
    oreBook_t expanded=*book;
    ore_upgrade(&expanded);
    for (int i=0;i<ORE_SLOTS;i++) {
        *bad=i;
        const oreNode_t *n=&expanded.node[i];
        for (int k=0;k<ORE_MEDIA;k++)
            if (!ore_media_valid(&expanded.media[i][k],k)) return "Invalid imported visual.";
        for (int p=0;p<ORE_MODULES;p++)
            if (n->ref[p]>=ORE_SLOTS) return "Invalid ability link.";
        if (n->look.missile>2 || n->look.impact>3) return "Invalid visual effect.";
        if (!memchr(n->tip,0,sizeof(n->tip)) || strspn(n->tip,ORE_TIP_CHARS)!=strlen(n->tip))
            return "Invalid tooltip.";
        const oreSpell_t *s=&book->spell[i];
        if (!memchr(s->name,0,sizeof(s->name))) return "Invalid spell name.";
        if (strspn(s->name,ORE_NAME_CHARS)!=strlen(s->name))
            return "Use letters, digits, spaces, hyphens and underscores.";
        if (s->bind>ORE_ANY_CASTER || s->delivery>ORE_LINE || s->aim>ORE_SELF ||
            s->relation>ORE_EITHER || s->art>3 || s->range>60 || s->speed>60 ||
            s->arc>40 || s->layer>ORE_AIR) return "Invalid spell settings.";
        for (int j=0;j<ORE_STEPS;j++) {
            const oreStep_t *e=&s->step[j];
            if (e->kind>ORE_RESTORE || e->scope>ORE_CHAIN || e->relation>ORE_EITHER ||
                e->condition>ORE_NOT_HERO) return "Invalid effect settings.";
        }
    }
    for (int i=0;i<ORE_SLOTS;i++) {
        *bad=i;
        oreSpell_t resolved=ore_resolve(&expanded,i);
        const oreSpell_t *s=&resolved;
        orePlan_t plan;
        const char *problem=ore_plan(s,&expanded.graph[expanded.node[i].ref[ORE_EFFECTS]],&plan);
        if (problem) return problem;
        if (s->bind==ORE_OFF) continue;
        if (!*s->name || !s->range || !s->speed) return "Set a name, range and speed.";
        if (s->aim==ORE_SELF && s->delivery!=ORE_INSTANT) return "Self casts use instant delivery.";
        if (s->delivery==ORE_HOMING && s->aim!=ORE_UNIT) return "Homing needs a unit target.";
        int count=0;
        for (int j=0;j<ORE_STEPS;j++) {
            const oreStep_t *e=&s->step[j];
            if (!e->kind) continue;
            if (!e->power || !e->repeat || e->repeat>10 || (e->repeat>1 && !e->interval) ||
                !e->limit || e->limit>24 || e->radius>60) return "Check effect strength, timing and target cap.";
            if (e->scope>=ORE_RADIUS && !e->radius) return "Area and chain effects require a radius.";
            if (e->scope==ORE_PRIMARY && s->aim==ORE_POINT && s->delivery!=ORE_LINE)
                return "Point casts need area, chain or caster effects.";
            count++;
        }
        if (!count) return "Add an effect or turn the spell off.";
    }
    return NULL;
}

static inline const char *ore_validate(const oreBook_t *book) {
    int bad;
    return ore_problem(book,&bad);
}

/* Values use tenths of seconds, 50-unit range steps, 25-unit radii and
 * 100 units/second for missile speed. Stun power is also in tenths. */
static inline void ore_preset(oreBook_t *book, int slot, int preset) {
    static const oreSpell_t presets[]={
        {"Cinder Bolt",ORE_RANGED,ORE_UNIT,ORE_ENEMY,ORE_HOMING,0,40,14,9,0,0,ORE_BOTH,
         {{ORE_DAMAGE,ORE_PRIMARY,ORE_ENEMY,65,0,0,1,0,1,ORE_ALWAYS},
          {ORE_STUN,ORE_PRIMARY,ORE_ENEMY,12,0,0,1,0,1,ORE_ALWAYS}}},
        {"Ember Field",ORE_RANGED,ORE_POINT,ORE_ENEMY,ORE_ARC,0,80,16,7,9,1,ORE_BOTH,
         {{ORE_DAMAGE,ORE_RADIUS,ORE_ENEMY,22,10,0,4,7,12,ORE_ALWAYS}}},
        {"Life Surge",ORE_RANGED,ORE_UNIT,ORE_ALLY,ORE_INSTANT,0,70,13,8,0,2,ORE_BOTH,
         {{ORE_HEAL,ORE_CHAIN,ORE_ALLY,55,12,0,1,0,5,ORE_HURT},
          {ORE_RESTORE,ORE_CASTER,ORE_ALLY,20,0,0,1,0,1,ORE_ALWAYS}}},
        {"Arc Lance",ORE_RANGED,ORE_POINT,ORE_ENEMY,ORE_LINE,0,50,18,11,0,3,ORE_BOTH,
         {{ORE_DAMAGE,ORE_PRIMARY,ORE_ENEMY,85,0,0,1,0,1,ORE_ALWAYS},
          {ORE_BURN,ORE_RADIUS,ORE_ENEMY,35,6,2,1,0,6,ORE_ALWAYS}}}
    };
    if (slot<0 || slot>=ORE_SLOTS || preset<0 || preset>=4) return;
    ore_upgrade(book);
    const oreSpell_t *s=presets+preset;
    oreNode_t *n=&book->node[slot];
    memcpy(book->spell[slot].name,s->name,sizeof(s->name));
    book->spell[slot].art=s->art;
    book->spell[slot].bind=s->bind;
    memset(n->tip,0,sizeof(n->tip));
    book->media[slot][ORE_ICON]=(oreMedia_t){0};
    for (int p=0;p<ORE_MODULES;p++) {
        ore_copy(book,slot,slot,p);
        if (p==ORE_EFFECTS) book->graph[n->ref[p]]=(oreGraph_t){0};
        if (p==ORE_VISUAL) {
            book->node[n->ref[p]].look=ore_style(s->art);
            book->media[n->ref[p]][ORE_SHOT]=(oreMedia_t){0};
            book->media[n->ref[p]][ORE_HIT]=(oreMedia_t){0};
        }
        else ore_fields(&book->spell[n->ref[p]],s,p);
    }
}
#endif
