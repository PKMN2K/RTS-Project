#ifndef WC3_EDITOR_SPELLS_H
#define WC3_EDITOR_SPELLS_H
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
typedef struct {
    char version[4];
    oreSpell_t spell[ORE_SLOTS];
} oreBook_t;
_Static_assert(sizeof(oreBook_t)==344,"OSP1 must be byte-stable");

static inline bool ore_present(const oreBook_t *book) {
    return !memcmp(book->version,"OSP1",4);
}

static inline const char *ore_validate(const oreBook_t *book) {
    if (!ore_present(book)) {
        const oreBook_t empty={0};
        return !memcmp(book,&empty,sizeof(empty)) ? NULL : "Unknown spell format.";
    }
    for (int i=0;i<ORE_SLOTS;i++) {
        const oreSpell_t *s=&book->spell[i];
        if (!memchr(s->name,0,sizeof(s->name))) return "Invalid spell name.";
        if (strspn(s->name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_")!=strlen(s->name))
            return "Use letters, digits, spaces, hyphens and underscores.";
        if (s->bind>ORE_ANY_CASTER || s->delivery>ORE_LINE || s->aim>ORE_SELF ||
            s->relation>ORE_EITHER || s->art>3 || s->range>60 || s->speed>60 ||
            s->arc>40 || s->layer>ORE_AIR) return "Invalid spell settings.";
        for (int j=0;j<ORE_STEPS;j++) {
            const oreStep_t *e=&s->step[j];
            if (e->kind>ORE_RESTORE || e->scope>ORE_CHAIN || e->relation>ORE_EITHER ||
                e->condition>ORE_NOT_HERO) return "Invalid effect settings.";
        }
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
    memcpy(book->version,"OSP1",4);
    book->spell[slot]=presets[preset];
}
#endif
