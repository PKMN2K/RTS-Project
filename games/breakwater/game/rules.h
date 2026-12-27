#ifndef BZ_RULES_H
#define BZ_RULES_H
#include "battle.h"

#define BZ_LIMIT 14 // active vehicles per faction
#define BZ_CAPTURE 40 // uncontested ticks to take the relay from neutral
#define BZ_RADIUS 3.6f // relay field, world units
#define BZ_FIRST_WAVE 300 // opening deployment window, ticks
#define BZ_INTERVAL 240 // ticks between enemy assaults

/* Costs, production ticks, life, collision, motion and weapon values are original match data. */
typedef struct {
    char const *id;
    int cost, ticks, hp;
    float radius, speed, range, period, damage, armor, altitude;
    uint64_t excluded_targets;
} blueprint_t;
#define BZ_BASE_ALLOY 4 // income per second with no relay
#define BZ_BONUS_ALLOY 6 // additional income while blue holds the relay
#define BZ_START_ALLOY 160 // initial balance
_Static_assert(2*BZ_LIMIT+3<=BZ_SLOTS,"Increase the slot pool and command mask before raising the cap");
enum { BW_CORE, BW_SKIFF, BW_BREAKER, BW_KESTREL, BW_KINDS };
#define BZ_AIR (1ull<<5) // OpenRealm target category
#define BZ_GROUND (1ull<<6) // OpenRealm target category
extern blueprint_t const plans[BW_KINDS];

#define BW_COLS 44 // authored tile columns centered on the battle origin
#define BW_ROWS 22 // authored rows leave a three-cell routing border on each side
/* Each stage records terrain runs and placements in tile coordinates. The two cores occupy slots 1 and 2. */
typedef struct { int team, kind, x, y; } bwActor_t;
typedef struct {
    uint8_t tiles[BW_ROWS][BW_COLS];
    bwActor_t actors[BZ_SLOTS];
    int present[3], count[3], used, bad;
} bwDesign_t;
int bw_edit(bwInput_t const *in);
int bw_commit(bwDesign_t *design);
#endif
