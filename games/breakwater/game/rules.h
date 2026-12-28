#ifndef BZ_RULES_H
#define BZ_RULES_H
#include "battle.h"
#include <limits.h>

#define BZ_LIMIT 14 // vehicles and non-core structures per faction
/* Repeated map awards and normal income share a signed snapshot field. */
static inline void bw_credit(bwState_t *s,int amount) {
    s->credits=s->credits>INT_MAX-amount ? INT_MAX : s->credits+amount;
}
#define BZ_CAPTURE 40 // uncontested ticks to take the relay from neutral
#define BZ_RADIUS 3.6f // relay field, world units
#define BZ_FIRST_WAVE 300 // opening deployment window, ticks
#define BZ_INTERVAL 240 // ticks between enemy assaults

/* Ability effect and targeting IDs are shared by the local inspector and host. */
enum { BW_HIT=1, BW_REPAIR, BW_SHIELD, BW_STASIS, BW_PUSH, BW_PULL, BW_BOOST };
enum { BW_UNIT, BW_AREA, BW_SELF };
enum { BW_RAY, BW_BOLT, BW_SHELL, BW_ROCKET };
#define BZ_POWERS 3 // command card slots per type
#define BZ_FARTHEST 3000 // hundredths of a cell, bounds the flight queue
#define BZ_SLOWEST 500 // hundredths of a cell per second, minimum projectile speed

/* Power is HP, hundredths of a cell for displacement or percent extra movement speed. */
typedef struct { int effect, power, reach, delay, blast, duration, cost, targets, aim, tint; } bwPower_t;

/* Definitions are copied with each map. Distances use hundredths and times use simulation ticks.
 * id is an internal catalog key. Authored display text never becomes an engine link. */
typedef struct {
    char id[16];
    int base, hp, armor, speed, height, damage, reach, delay, targets, cost, ticks, producer, income, footprint;
    float radius;
    int shot, velocity, blast, falloff, tint, energy, regen;
    bwPower_t slots[BZ_POWERS];
} blueprint_t;

/* Field order is part of the local editor interface. Export names and bounds alongside the defaults. */
typedef struct { char const *key; int offset, low, high; } bwField_t;
enum { BW_CORE, BW_SKIFF, BW_BREAKER, BW_KESTREL, BW_RELAY, BW_OUTPOST, BW_STANDARD, BW_KINDS=25 };
extern blueprint_t const defaults[BW_KINDS];
extern blueprint_t const *plans;
extern bwField_t const fields[];
extern int const bw_fields, bw_power_fields;
extern bwField_t const power_fields[];
void bw_combat_init(bwState_t *state);
void bw_flights(void);
void bw_status(void);
int bw_cast(bwInput_t const *in);
static inline int bw_value(blueprint_t const *p, int i) {
    return *(int const *)((char const *)p+fields[i].offset);
}
static inline int bw_structure(int base) { return base==BW_CORE || base==BW_OUTPOST; }
#define BZ_BASE_ALLOY 4 // income per second with no relay
#define BZ_BONUS_ALLOY 6 // additional income while blue holds the relay
#define BZ_START_ALLOY 160 // initial balance
_Static_assert(2*BZ_LIMIT+3<=BZ_SLOTS,"Increase the slot pool and command mask before raising the cap");
#define BZ_AIR (1ull<<5) // OpenRealm target category
#define BZ_GROUND (1ull<<6) // OpenRealm target category


#define BW_COLS 44 // authored tile columns centered on the battle origin
#define BW_ROWS 22 // authored rows leave a three-cell routing border on each side
/* Each stage records terrain runs and placements in tile coordinates. The two cores occupy slots 1 and 2. */
typedef struct { int team, kind, x, y; } bwActor_t;
typedef struct { int op, a, b, c; } bwTerm_t;
typedef struct {
    int flags, nchecks, nactions;
    bwTerm_t event, checks[BW_CHECKS], actions[BW_ACTIONS];
} bwRule_t;
typedef struct {
    bwRule_t rules[BW_TRIGGERS];
    int rule_count, waves_off;
    blueprint_t types[BW_KINDS];
    uint8_t tiles[BW_ROWS][BW_COLS];
    bwActor_t actors[BZ_SLOTS];
    int present[3], count[3], used, bad;
} bwDesign_t;
int bw_add_term(bwDesign_t *d,bwInput_t const *in);
int bw_valid_rules(bwDesign_t const *d);
void bw_triggers(bwState_t *s,bwDesign_t const *d);
int bw_deploy(int team,int kind,int cell);
void bw_advance(int team,int cell);
int bw_edit(bwInput_t const *in);
int bw_commit(bwDesign_t *design);
#endif
