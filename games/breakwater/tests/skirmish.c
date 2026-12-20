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

int main(void) {
    bwState_t const *s=order(BW_RESET,0,0);
    assert(s->count[1]==4 && s->count[2]==3 && s->credits==160);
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
    assert(s->count[1]==5 && !s->queued);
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
            if (ua.team!=1 || ub.team!=1 || !ua.hp || !ub.hp) continue;
            assert(hypotf(ua.x-ub.x,ua.y-ub.y)>.1f);
        }
    }
    assert(latest>=16); /* Starting nine, two attackers and at least five more defenders. */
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
    assert(!s->kills && s->tick==0 && !s->queued && s->count[1]==4);
    step(3600);
    printf("Unattended: winner %d, tick %d\n",s->winner,s->tick);
    assert(s->winner==2);
    bw_shutdown();
    puts("Skirmish tests passed");
}
