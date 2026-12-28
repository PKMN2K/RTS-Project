#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static void step(int n) {
    for (int i=0; i<n; i++) bw_dispatch(&(bwInput_t){BW_STEP});
}
static bwState_t const *order(int op, int mask, int target) {
    return bw_dispatch(&(bwInput_t){.op=op, .mask=mask, .target=target});
}

static void flight(void) {
    bwState_t const *s=order(BW_RESET,0,0);
    int air=1<<10;
    assert(s->units[10].kind==3 && s->units[11].kind==3);
    assert(s->units[10].altitude>3 && s->units[3].altitude==0);
    order(BW_TRAIN,0,3);
    assert(s->queued==1 && s->credits==65 && s->left==45);
    order(BW_CANCEL,0,0);
    assert(!s->queued && s->credits==160);
    /* A rock is a legal hover position. Ground armor below must never be pushed. */
    bw_dispatch(&(bwInput_t){BW_MOVE,air,0,-550,-400});
    step(25);
    assert(!s->units[10].moving && fabsf(s->units[10].x+5.5f)<.01f && fabsf(s->units[10].y+4)<.01f);
    float ax=s->units[3].x,ay=s->units[3].y;
    bw_dispatch(&(bwInput_t){BW_MOVE,air,0,(int)roundf(ax*100),(int)roundf(ay*100)});
    step(22);
    assert(fabsf(s->units[3].x-ax)+fabsf(s->units[3].y-ay)<.01f);
    assert(fabsf(s->units[10].x-ax)+fabsf(s->units[10].y-ay)<.01f);
    order(BW_ADVANCE,air,0);
    step(85);
    assert(!s->held && !s->power && !s->units[10].moving);
    order(BW_TRAIN,0,3);
    step(45);
    assert(s->count[1]==6 && s->units[12].kind==3);
    order(BW_MOVE,1<<12,0);
    step(40);
    assert(hypotf(s->units[12].x-s->units[10].x,s->units[12].y-s->units[10].y)>2.35f);
    /* Keep a squad formation at the map edge without stacking slots on the boundary. */
    bw_dispatch(&(bwInput_t){BW_MOVE,air|(1<<12),0,-2100,-1000});
    step(50);
    assert(s->units[10].x>=-21 && s->units[12].x>=-21);
    assert(!s->units[10].moving && !s->units[12].moving);
    assert(hypotf(s->units[10].x-s->units[12].x,s->units[10].y-s->units[12].y)>2.65f);
    /* Crossing a long horizontal lane should put two aircraft abreast. */
    bw_dispatch(&(bwInput_t){BW_MOVE,air|(1<<12),0,0,-700});
    step(50);
    assert(!s->units[10].moving && !s->units[12].moving);
    assert(fabsf(s->units[10].y-s->units[12].y)>2.65f);
    order(BW_RESET,0,0);
    assert(order(BW_TARGET,1<<6,11)->result==BW_NO_WEAPON);
    assert(!s->units[6].moving);
    assert(order(BW_TARGET,(1<<6)|air,11)->result==BW_OK);
    assert(s->units[10].moving && !s->units[6].moving);
    step(44);
    assert(s->units[11].hp<s->units[11].max_hp);
    order(BW_RESET,0,0);
    /* Transit ignores targets, then restores local defense on arrival. */
    bw_dispatch(&(bwInput_t){BW_MOVE,air,0,800,0});
    for (int i=0;i<39;i++) {
        step(1);
        if (s->units[10].moving) assert(!s->units[10].victim);
        assert(s->units[9].victim!=10); /* A holding Breaker must skip the aircraft. */
    }
    assert(!s->units[10].moving && s->units[7].hp<s->units[7].max_hp);
    order(BW_RESET,0,0);
    order(BW_TARGET,air,7);
    step(42);
    assert(s->units[7].hp<s->units[7].max_hp && s->units[10].hp<s->units[10].max_hp);
    puts("Flight tests passed");
}

/* Feed the same row runs and placements as the editor. A bad draft must leave the battle alive. */
static void stage(int crossing) {
    order(BW_BEGIN,0,0);
    for (int y=0;y<22;y++) {
        bw_dispatch(&(bwInput_t){BW_PAINT,44,1,0,y});
        bw_dispatch(&(bwInput_t){BW_PAINT,3,crossing,20,y});
    }
    bw_dispatch(&(bwInput_t){BW_PLACE,2,0,37,14});
    bw_dispatch(&(bwInput_t){BW_PLACE,1,0,5,6});
    bw_dispatch(&(bwInput_t){BW_PLACE,0,4,28,7});
    bw_dispatch(&(bwInput_t){BW_PLACE,1,1,13,7});
    bw_dispatch(&(bwInput_t){BW_PLACE,1,3,13,10});
}

static void editor(void) {
    bwState_t const *s=order(BW_RESET,0,0);
    step(7);
    order(BW_BEGIN,0,0);
    assert(bw_dispatch(&(bwInput_t){BW_PAINT,45,1,0,0})->result==BW_INVALID);
    assert(bw_dispatch(&(bwInput_t){BW_PLACE,4,9,0,0})->result==BW_INVALID);
    assert(order(BW_PLAY,0,0)->result==BW_INVALID && s->tick==7 && s->count[1]==5);
    stage(0);
    assert(order(BW_PLAY,0,0)->result==0 && !s->tick && s->count[1]==2 && !s->count[2]);
    assert(s->units[1].x==-16.5f && s->units[2].y==3.5f);
    bw_dispatch(&(bwInput_t){BW_MOVE,(1<<3)|(1<<4),0,650,-350});
    step(90);
    assert(s->units[3].x<0 && s->units[4].x>5 && !s->held);
    stage(4);
    order(BW_PLAY,0,0);
    bw_dispatch(&(bwInput_t){BW_MOVE,1<<3,0,650,-350});
    step(60);
    assert(s->units[3].x<0);
    stage(5);
    order(BW_PLAY,0,0);
    order(BW_TRAIN,0,1);
    bw_dispatch(&(bwInput_t){BW_MOVE,1<<3,0,650,-350});
    step(90);
    assert(s->units[3].x>5 && s->held==1 && s->count[1]==3);
    assert(hypotf(s->units[5].x+16.5f,s->units[5].y+4.5f)<6);
    stage(1);
    assert(bw_dispatch(&(bwInput_t){BW_PLACE,1,0,6,6})->result==BW_INVALID);
    assert(order(BW_PLAY,0,0)->result==BW_INVALID && s->held==1);
    stage(1);
    bw_dispatch(&(bwInput_t){BW_PAINT,1,4,5,6});
    assert(order(BW_PLAY,0,0)->result==BW_INVALID);
    order(BW_RESET,0,0);
    assert(s->units[1].x==-17.5f && s->count[1]==5);
    puts("Editor map tests passed");
}

/* Use numeric operations here to pin the public local bridge, including the field order. */
static void objects(void) {
    bwState_t const *s=order(BW_RESET,0,0);
    stage(1);
    assert(order(13,6,3)->result==BW_OK); /* A duplicate aircraft with independent vitals. */
    bw_dispatch(&(bwInput_t){14,6,0,321});
    bw_dispatch(&(bwInput_t){14,6,3,425});
    bw_dispatch(&(bwInput_t){14,6,8,25});
    bw_dispatch(&(bwInput_t){14,6,9,8});
    bw_dispatch(&(bwInput_t){14,6,10,7}); /* Produced by an outpost. */
    order(13,7,5);
    bw_dispatch(&(bwInput_t){14,7,0,555});
    bw_dispatch(&(bwInput_t){14,7,11,9});
    bw_dispatch(&(bwInput_t){14,7,4,42});
    bw_dispatch(&(bwInput_t){14,7,5,750});
    bw_dispatch(&(bwInput_t){14,7,6,15});
    bw_dispatch(&(bwInput_t){14,7,7,2}); /* Air only. */
    bw_dispatch(&(bwInput_t){BW_PLACE,1,7,11,15});
    bw_dispatch(&(bwInput_t){BW_PLACE,2,6,17,15});
    bw_dispatch(&(bwInput_t){BW_PLACE,2,1,15,15});
    assert(order(BW_PLAY,0,0)->result==0 && s->units[5].hp==555 && s->units[4].max_hp==100);
    assert(s->units[6].hp==321 && fabsf(s->units[6].altitude-4.25f)<.01f);
    assert(order(BW_MOVE,1<<5,0)->result==BW_INVALID);
    assert(order(BW_TRAIN,0,7)->result==BW_INVALID);
    assert(order(BW_TRAIN,0,6)->result==0 && s->credits==135 && s->left==8);
    step(1);
    assert(s->units[6].hp==279 && s->units[7].hp==110);
    step(9);
    assert(s->units[8].kind==6 && s->units[8].hp==321 && s->credits==148);
    assert(hypotf(s->units[8].x-s->units[5].x,s->units[8].y-s->units[5].y)<4);
    assert(s->units[5].x==-10.5f && s->units[5].y==4.5f && s->units[6].hp==279);
    /* An invalid field must neither change the active battle nor survive RESET. */
    stage(1);
    order(13,6,2);
    assert(bw_dispatch(&(bwInput_t){14,6,0,-1})->result==BW_INVALID);
    assert(order(BW_PLAY,0,0)->result==BW_INVALID && s->tick==10 && s->units[8].hp==321);
    assert(order(BW_TRAIN,0,6)->result==0 && s->left==8);
    order(BW_RESET,0,0);
    assert(order(BW_TRAIN,0,6)->result==BW_INVALID);
    /* Losing the last production building does not end the match. Revenue stops and the queued order refunds. */
    stage(1);
    bw_dispatch(&(bwInput_t){14,1,10,5});
    bw_dispatch(&(bwInput_t){14,5,0,1});
    bw_dispatch(&(bwInput_t){14,5,11,8});
    bw_dispatch(&(bwInput_t){14,5,7,0});
    bw_dispatch(&(bwInput_t){BW_PLACE,1,5,10,16});
    bw_dispatch(&(bwInput_t){BW_PLACE,2,3,14,16});
    assert(order(BW_PLAY,0,0)->result==0 && s->income==12);
    assert(order(BW_TRAIN,0,1)->result==0 && s->credits==100);
    step(1);
    assert(!s->winner && !s->units[5].hp && s->income==4 && s->count[1]==2);
    assert(order(BW_TRAIN,0,1)->result==BW_NO_PRODUCER && s->credits==100);
    step(29);
    assert(!s->queued && s->credits==172 && s->count[1]==2);
    stage(1);
    bw_dispatch(&(bwInput_t){14,1,10,6});
    assert(order(BW_PLAY,0,0)->result==BW_INVALID);
    stage(1);
    bw_dispatch(&(bwInput_t){14,1,3,400});
    bw_dispatch(&(bwInput_t){BW_PAINT,1,0,13,7});
    assert(order(BW_PLAY,0,0)->result==0 && s->units[3].altitude==4);
    order(BW_RESET,0,0);
    puts("Object catalog tests passed");
}

int main(void) {
    objects();
    editor();
    flight();
    bwState_t const *s=order(BW_RESET,0,0);
    assert(s->count[1]==5 && s->count[2]==4 && s->credits==160);
    assert(!s->winner && !s->held && !s->tick);
    /* Clients cannot order enemy tanks or charge the queue beyond its available credit. */
    int all=0x7ffffff8;
    assert(order(BW_TARGET,all,1)->result==BW_INVALID);
    assert(order(BW_TARGET,all,BZ_SLOTS)->result==BW_INVALID);
    assert(order(BW_TARGET,1<<7,2)->result==BW_INVALID);
    assert(order(BW_TARGET,all,2)->result==BW_OK);
    order(BW_MOVE,all,0);
    assert(s->units[3].moving && !s->units[7].moving);
    order(BW_HOLD,all,0);
    assert(!s->units[3].moving);
    order(BW_TRAIN,0,2);
    assert(s->credits==50 && s->queued==1);
    order(BW_TRAIN,0,1);
    assert(s->credits==50 && s->queued==1);
    step(61);
    assert(s->count[1]==6 && !s->queued);
    order(BW_TRAIN,0,1);
    int charged=s->credits;
    order(BW_CANCEL,0,0);
    assert(s->credits==charged+60 && !s->queued && !s->left);
    /* The launch lanes must still be distinct after the fifth reinforcement. */
    order(BW_RESET,0,0);
    int latest=0;
    for (int i=0;i<650 && !s->winner;i++) {
        if (s->credits>=60) order(BW_TRAIN,0,1);
        step(1);
        for (int a=3;a<BZ_SLOTS;a++) for (int b=3;b<a;b++) {
            bwUnit_t ua=s->units[a],ub=s->units[b];
            if (ua.team==1 && ua.serial>latest) latest=ua.serial;
            if (ua.kind==3 || ub.kind==3 || ua.team!=1 || ub.team!=1 || !ua.hp || !ub.hp) continue;
            assert(hypotf(ua.x-ub.x,ua.y-ub.y)>.1f);
        }
    }
    assert(latest>=18); /* Starting eleven, two attackers and at least five more defenders. */
    order(BW_RESET,0,0);
    order(BW_ADVANCE,all,0);
    step(100);
    assert(s->held==1 && s->credits>200);
    /* Attack a structure through a contested lane. Surviving armor must be able to kill the core. */
    for (int t=0;t<180 && !s->winner;t++) {
        if (!(t%5)) {
            order(BW_TRAIN,0,1);
            bw_dispatch(&(bwInput_t){BW_ADVANCE,all,0,1760,0});
        }
        step(10);
    }
    printf("Offensive: winner %d, tick %d, kills %d\n",s->winner,s->tick,s->kills);
    assert(s->winner==1 && s->kills>0);
    int final=s->tick;
    step(2);
    assert(s->tick==final);
    order(BW_RESET,0,0);
    assert(!s->kills && s->tick==0 && !s->queued && s->count[1]==5);
    step(3600);
    printf("Unattended: winner %d, tick %d\n",s->winner,s->tick);
    assert(s->winner==2);
    bw_shutdown();
    puts("Skirmish tests passed");
}
