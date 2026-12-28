/* Mission rules must run against the real simulation, including production and unit movement. */
#include "rules.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bwState_t const *s;
static int cmd(bwInput_t in) { s=bw_dispatch(&in); return s->result; }
#define ok(...) assert(!cmd((bwInput_t){__VA_ARGS__}))
static void ticks(int n) { while (n-->0) ok(BW_STEP); }
static void setup(void) {
    ok(BW_BEGIN);
    for (int y=0;y<BW_ROWS;y++) ok(BW_PAINT,BW_COLS,1,0,y);
    ok(BW_PLACE,1,0,5,10);
    ok(BW_PLACE,2,0,38,10);
    ok(BW_PLACE,0,4,22,10);
    ok(BW_PLACE,1,1,19,10);
    ok(BW_MISSION,1);
}
static void mission(void) {
    setup();
    ok(BW_RULE,3);
    ok(BW_EVENT,1);
    ok(BW_DO,1);
    ok(BW_RULE,3);
    ok(BW_EVENT,4,1);
    ok(BW_IF,7,1,0);
    ok(BW_DO,2);
    ok(BW_DO,5,21,3,454);
    ok(BW_DO,7,1,1);
    ok(BW_DO,3);
    ok(BW_RULE,1);
    ok(BW_EVENT,9);
    ok(BW_IF,3,1,3,2);
    ok(BW_IF,7,1,1);
    ok(BW_DO,4,100);
    ok(BW_RULE,5);
    ok(BW_EVENT,3,2);
    ok(BW_IF,1,2);
    ok(BW_IF,2,200);
    ok(BW_DO,4,10);
    ok(BW_RULE,0);
    ok(BW_EVENT,1);
    ok(BW_DO,8,2);
    ok(BW_RULE,3);
    ok(BW_EVENT,2,7);
    ok(BW_DO,8,1);
    ok(BW_DO,4,500);
    ok(BW_PLAY);
    assert(s->goal==1 && !s->done && s->credits==160 && !s->wave);
    ticks(39);
    assert(!s->done && s->count[1]==1 && !s->fires[3]);
    ticks(1);
    assert(s->done && s->count[1]==3 && s->flags==1 && s->credits==292);
    assert(s->messages==1 && s->notes[0]==10 && s->fires[2]==1 && s->fires[3]==1);
    assert(s->units[4].hp && s->units[5].hp && s->units[4].x==-7.5f);
    ticks(29);
    assert(!s->messages && s->fires[2]==1 && s->fires[3]==2 && s->last[3]==60 && !s->winner);
    ticks(2);
    assert(s->winner==1 && s->ending==31 && s->tick==70 && s->credits==332);
    ok(BW_PLAY);
    assert(!s->tick && !s->flags && !s->done && !s->winner && !s->fires[1]);
    ok(BW_RESET);
    assert(!s->goal && s->wave==BZ_FIRST_WAVE && !s->fires[0]);
}
static void reserves(void) {
    setup();
    ok(BW_RULE,1);
    ok(BW_EVENT,5,1,459,1);
    ok(BW_DO,4,10);
    ok(BW_RULE,3);
    ok(BW_EVENT,2,1);
    for (int i=0;i<3;i++) ok(BW_DO,5,61,1,460);
    ok(BW_RULE,3);
    ok(BW_EVENT,8,1);
    ok(BW_DO,6,1,465);
    ok(BW_PLAY);
    assert(s->fires[0]==1);
    ok(BW_TRAIN,0,1);
    ticks(10);
    assert(s->queued && s->count[1]==13 && s->missed[1]==6);
    ticks(s->left);
    assert(s->count[1]==14 && s->fires[2]==1 && s->fires[0]==1);
    ticks(310);
    assert(!s->count[2] && !s->wave);
}
static void casualties(void) {
    setup();
    ok(BW_PLACE,2,2,16,10);
    ok(BW_PROPERTY,2,0,1); /* A one-hit target inside the real weapon radius. */
    ok(BW_RULE,1);
    ok(BW_EVENT,7,2,2);
    ok(BW_IF,4,2,2,0);
    ok(BW_IF,9,1,459,1);
    ok(BW_DO,7,8,1);
    ok(BW_RULE,1);
    ok(BW_EVENT,6,1);
    ok(BW_IF,5,1);
    ok(BW_IF,7,8,1);
    ok(BW_DO,4,30);
    ok(BW_RULE,3);
    ok(BW_EVENT,9);
    ok(BW_IF,8,3);
    ok(BW_DO,8,2);
    ok(BW_PLAY);
    ticks(26);
    assert(s->kills==1 && s->fires[0]==1 && s->fires[1]==1 && !s->winner);
    ticks(4);
    assert(s->tick==30 && s->winner==2 && s->ending==13);
}

static void custom_type(void) {
    setup();
    ok(BW_DEFINE,6,1);
    ok(BW_PROPERTY,6,10,-1); /* Map-only Skiff variant. */
    ok(BW_RULE,3);
    ok(BW_EVENT,1);
    ok(BW_DO,5,12,6,461);
    ok(BW_RULE,3);
    ok(BW_EVENT,5,2,461,1);
    ok(BW_IF,3,2,6,1);
    ok(BW_DO,7,3,1);
    ok(BW_PLAY);
    assert(s->flags==4 && s->units[4].kind==6 && s->units[4].team==2);
    assert(cmd((bwInput_t){BW_TRAIN,0,6})==BW_INVALID);
    /* An uncommittable replacement must not reset or mutate the current match. */
    ok(BW_BEGIN);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    ticks(1);
    assert(s->flags==4 && s->units[4].kind==6 && s->tick==1);
}

static void invalid(void) {
    setup();
    assert(cmd((bwInput_t){BW_DO,1})==BW_INVALID);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    setup();
    ok(BW_RULE,3);
    ok(BW_EVENT,1);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    setup();
    ok(BW_RULE,3);
    ok(BW_EVENT,1);
    ok(BW_DO,5,11,5,56);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    setup();
    ok(BW_RULE,3);
    ok(BW_EVENT,3,0);
    ok(BW_DO,8,2);
    assert(cmd((bwInput_t){BW_PLAY})==BW_INVALID);
    setup();
    for (int i=0;i<BW_TRIGGERS;i++) {
        ok(BW_RULE,1);
        ok(BW_EVENT,1);
        for (int j=0;j<BW_ACTIONS;j++) ok(BW_DO,3);
    }
    char const *json=bw_snapshot((int[]){BW_PLAY,0,0,0,0});
    assert(strstr(json,"\"notes\":[1,2,3,") && s->messages==BW_TRIGGERS*BW_ACTIONS);
    assert(cmd((bwInput_t){BW_RULE,1})==BW_INVALID);
}
int main(void) {
    mission();
    reserves();
    casualties();
    custom_type();
    invalid();
    bw_shutdown();
    puts("BREAKWATER PASS: mission timing, ordered effects, production, deployment and validation");
}
