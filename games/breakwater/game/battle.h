#ifndef BZ_BATTLE_H
#define BZ_BATTLE_H
#include <stdint.h>

/* One match per process. Slot zero is the local client. 1/2 are cores, 3..30 hold mobile units and outposts. */
#define BZ_SLOTS 31 // fits one positive signed order mask
#define BZ_QUEUE 5 // production slots
#define BZ_COAST 64 // polygon samples defining the play surface
#define BZ_ROCKS 4 // impassable ridges
enum { BW_RESET, BW_STEP, BW_TRAIN, BW_MOVE, BW_ADVANCE, BW_TARGET, BW_HOLD, BW_CANCEL, BW_MAP,
       BW_BEGIN, BW_PAINT, BW_PLACE, BW_PLAY, BW_DEFINE, BW_PROPERTY, BW_LIBRARY, BW_POWER, BW_CAST };
enum { BW_OK, BW_CREDIT, BW_CAP, BW_FULL, BW_INVALID, BW_NO_WEAPON, BW_NO_PRODUCER,
       BW_COOLING, BW_DRAINED, BW_RANGE, BW_FROZEN, BW_NO_EFFECT };

/* Ground-plane coordinates in hundredths of a world unit, mask indexes edicts. */
typedef struct { int op, mask, target, x, y; } bwInput_t;
typedef struct { float x,y,r; } bwPoint_t;
typedef struct {
    int team, kind, moving, hp, max_hp, serial, victim;
    float x, y, angle, altitude;
    int travel, energy, shield, frozen, boosted, cooldown[3], barrier; /* Ticks except energy and shield HP. */
} bwUnit_t;
typedef struct {
    int tick, credits, power, held, winner, kills, count[3], queued, queue[BZ_QUEUE], left, wave, result, income;
    int affected; /* Successful cast recipients, one bit per slot. */
    bwPoint_t shore[BZ_COAST], rocks[BZ_ROCKS];
    bwUnit_t units[BZ_SLOTS];
} bwState_t;

bwState_t const *bw_dispatch(bwInput_t const *input);
char const *bw_snapshot(int const args[5]);
void bw_shutdown(void);
#endif
