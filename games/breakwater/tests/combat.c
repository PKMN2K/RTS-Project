/* Exercise the local wire operations against the real host and order scheduler. */
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static bwState_t const *s;
static int cmd(bwInput_t in) { s=bw_dispatch(&in); return s->result; }
static void ticks(int n) {
    while (n--) assert(!cmd((bwInput_t){BW_STEP}));
}
static void field(int k,int i,int v) { assert(!cmd((bwInput_t){BW_PROPERTY,k,i,v})); }
static void setup(void) {
    assert(!cmd((bwInput_t){BW_BEGIN}));
    for (int i=0;i<22;i++) assert(!cmd((bwInput_t){BW_PAINT,44,1,0,i}));
    bwInput_t const spawns[]={
        {BW_PLACE,1,0,4,6},{BW_PLACE,2,0,39,12},{BW_PLACE,0,4,28,8},
        {BW_PLACE,1,1,13,7},{BW_PLACE,2,2,17,7},{BW_PLACE,2,2,19,7},
        {BW_PLACE,2,3,18,7},{BW_PLACE,1,5,13,13}
    };
    for (int i=0;i<sizeof(spawns)/sizeof(*spawns);i++) assert(!cmd(spawns[i]));
    for (int i=1;i<=5;i++) if (i!=4) field(i,7,0);
}
static void skill(int kind,int slot,int effect) {
    /* effect, power, reach, cooldown, radius, duration, cost, targets, aim, tint */
    int const values[]={effect,50,900,20,0,6,30,3,0,1};
    for (int i=0;i<10;i++) assert(!cmd((bwInput_t){16,kind,slot,i,values[i]}));
}
static void play(void) { assert(!cmd((bwInput_t){BW_PLAY})); }
static int cast(int who,int slot,int dst) { return cmd((bwInput_t){17,1<<who,slot,dst}); }

/* Timers must expire through STEP, including on stationary casters and moving targets. */
static void statuses(void) {
    setup();
    skill(5,0,3);
    skill(5,1,2);
    skill(5,2,4);
    field(2,4,32);
    field(2,5,450);
    field(2,6,3);
    field(2,7,1);
    play();
    assert(!cast(7,0,3));
    assert(s->units[3].shield==50);
    ticks(1);
    assert(s->units[3].shield==18 && s->units[3].hp==110);
    ticks(3);
    assert(!s->units[3].shield && s->units[3].hp==96);
    assert(!cast(7,1,3) && s->units[3].hp==110);
    assert(!cast(7,2,4) && s->units[4].frozen==6);
    ticks(6);
    assert(!s->units[4].frozen && s->units[3].hp==110);
    ticks(1);
    assert(s->units[3].hp==78);
    setup();
    field(1,3,350); /* A clear flight lane above the production building. */
    skill(1,0,7);
    skill(1,1,3);
    play();
    assert(!cast(3,1,3) && !cast(3,0,3));
    assert(!cmd((bwInput_t){BW_MOVE,1<<3,0,-850,550}));
    float y=s->units[3].y;
    ticks(1);
    assert(fabsf((s->units[3].y-y)-.63f)<.001f);
    ticks(5);
    assert(!s->units[3].boosted && !s->units[3].shield);
    y=s->units[3].y;
    ticks(1);
    assert(fabsf((s->units[3].y-y)-.42f)<.001f);
}

/* Area membership uses the world plane. The primary cannot take the same hit twice. */
static void area(void) {
    setup();
    skill(1,0,1);
    skill(1,1,6);
    skill(1,2,5);
    assert(!cmd((bwInput_t){16,1,0,4,215}));
    assert(!cmd((bwInput_t){16,1,0,8,1}));
    assert(!cmd((bwInput_t){16,1,0,7,1}));
    assert(!cmd((bwInput_t){16,1,1,1,850}));
    assert(!cmd((bwInput_t){16,1,2,1,650}));
    play();
    assert(cmd((bwInput_t){17,1<<3,0,1500,0})==BW_RANGE);
    assert(cmd((bwInput_t){17,1<<3,0,-1000,0})==BW_NO_EFFECT);
    assert(s->units[3].energy==100);
    assert(!cmd((bwInput_t){17,1<<3,0,-350,-350}));
    assert(s->affected==((1<<4)|(1<<5)) && s->units[4].hp==157 && s->units[5].hp==157);
    assert(s->units[6].hp==100 && s->units[3].hp==110);
    assert(!cast(3,2,4) && s->units[4].x<-4.f && s->units[4].x>-4.5f);
    assert(!cast(3,1,4) && s->units[4].x<-6 && s->units[4].x>-7.12f);
    assert(cast(3,0,0)==BW_COOLING);
    assert(cmd((bwInput_t){17,1<<3|1<<7,1,4})==BW_INVALID);
    setup();
    assert(cmd((bwInput_t){16,1,3,0,1})==BW_INVALID);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID && s->units[4].hp==157);
    setup();
    assert(!cmd((bwInput_t){16,1,1,0,1}));
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    setup();
    skill(1,0,1);
    assert(!cmd((bwInput_t){16,1,0,8,1}));
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    setup();
    skill(1,0,1);
    field(1,18,20);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    assert(cmd((bwInput_t){BW_RESET})==BW_OK && cast(3,0,7)==BW_INVALID);
}

/* The launch record is distinct from the replacement occupying the same slot. */
static void recycled(void) {
    setup();
    field(1,13,3);
    field(1,14,500);
    field(1,4,75);
    field(1,7,1);
    field(2,4,500);
    field(2,5,410);
    field(2,7,1);
    field(3,9,2);
    play();
    assert(!cmd((bwInput_t){BW_TRAIN,0,3}));
    ticks(1);
    assert(!s->units[3].hp && s->units[3].travel==8);
    ticks(1);
    assert(s->units[3].kind==3 && s->units[3].hp==100);
    ticks(7);
    assert(s->units[4].hp==132 && s->units[3].hp==100);
    /* Reset cancels every pending missile. */
    setup();
    field(1,13,3);
    field(1,7,3);
    play();
    ticks(1);
    setup();
    play();
    ticks(10);
    assert(s->units[4].hp==205);
}

int main(void) {
    statuses();
    area();
    recycled();
    setup();
    field(1,4,42);
    field(1,7,1);
    field(1,13,2);
    field(1,14,1000);
    field(1,15,275);
    field(1,16,50);
    play();
    ticks(1);
    assert(s->units[3].victim==4 && s->units[4].hp==205);
    ticks(3);
    assert(s->units[4].hp==205);
    ticks(1);
    assert(s->units[4].hp==165 && s->units[5].hp==186);
    assert(s->units[6].hp==100 && s->units[7].hp==320);
    setup();
    skill(1,0,1);
    skill(1,1,4);
    skill(1,2,5);
    skill(5,0,3);
    skill(5,1,2);
    skill(5,2,7);
    skill(2,0,1);
    play();
    assert(cast(4,0,3)==BW_INVALID && cast(3,0,7)==BW_INVALID && cast(3,0,2)!=BW_OK);
    assert(!cast(3,0,4) && s->units[4].hp==157);
    assert(cast(3,0,4)!=BW_OK && s->units[4].hp==157);
    assert(!cast(3,1,4));
    float x=s->units[4].x;
    assert(!cast(3,2,4) && s->units[4].x>x && s->units[4].x<s->units[5].x);
    assert(cast(7,1,3)!=BW_OK && !cast(7,2,3));
    ticks(20);
    assert(cast(3,0,4)==BW_DRAINED);
    ticks(20);
    assert(!cast(3,0,4));
    puts("Combat editor launch, splash, ownership, range, powers and cooldowns passed");
    bw_shutdown();
}
