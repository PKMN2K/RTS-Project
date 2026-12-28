/* Bounded, map-local mission rules. Numeric block IDs match godot/triggers.gd.
 * Evaluate on a fresh match and after each simulation tick, never on UI commands. */
#include "rules.h"
#include <stddef.h>

enum { ENABLED=1, ONCE=2, ANY=4 };
enum { START=1, AT, EVERY, CAPTURE, ENTER, THRESHOLD, LOST, TRAINED, RISING };
enum { HOLDER=1, BALANCE, MINIMUM, MAXIMUM, KILLS, DAMAGED, SWITCH, ELAPSED, OCCUPIED };
enum { OBJECTIVE=1, COMPLETE, MESSAGE, AWARD, REINFORCE, MARCH, SET_SWITCH, END };

int bw_add_term(bwDesign_t *d,bwInput_t const *in) {
    if (in->op==BW_MISSION) {
        if (in->mask<0 || in->mask>1) return 0;
        d->waves_off=in->mask;
        return 1;
    }
    if (in->op==BW_RULE) {
        if (in->mask<0 || in->mask>7 || d->rule_count>=BW_TRIGGERS) return 0;
        d->rules[d->rule_count++].flags=in->mask;
        return 1;
    }
    if (!d->rule_count || !in->mask) return 0;
    bwRule_t *r=&d->rules[d->rule_count-1];
    bwTerm_t term={in->mask,in->target,in->x,in->y};
    if (in->op==BW_EVENT && !r->event.op) r->event=term;
    else if (in->op==BW_IF && r->nchecks<BW_CHECKS) r->checks[r->nchecks++]=term;
    else if (in->op==BW_DO && r->nactions<BW_ACTIONS) r->actions[r->nactions++]=term;
    else return 0;
    return 1;
}

static int side(int a) { return a==1 || a==2; }
static int cell(int a) { return a>=0 && a<BW_COLS*BW_ROWS; }
static int region(bwTerm_t t) { return side(t.a) && cell(t.b) && t.c>=1 && t.c<=12; }
static int bit(bwTerm_t t) { return t.a>=1 && t.a<=8 && (t.b==0 || t.b==1); }
static int type(bwDesign_t const *d,int k) {
    return k>0 && k<BW_KINDS && d->types[k].id[0];
}
static int event_ok(bwDesign_t const *d,bwTerm_t t) {
    switch (t.op) {
    case START: case RISING: return 1;
    case AT: case EVERY: return t.a>=1 && t.a<=3600;
    case CAPTURE: return side(t.a);
    case ENTER: return region(t);
    case THRESHOLD: return t.a>=1 && t.a<=999;
    case LOST: return side(t.a) && type(d,t.b);
    case TRAINED: return type(d,t.a) && d->types[t.a].speed && d->types[t.a].producer>=0;
    default: return 0;
    }
}
static int check_ok(bwDesign_t const *d,bwTerm_t t) {
    switch (t.op) {
    case HOLDER: return t.a>=0 && t.a<=2;
    case BALANCE: return t.a>=1 && t.a<=9999;
    case MINIMUM: case MAXIMUM:
        return side(t.a) && type(d,t.b) && t.c>=0 && t.c<=BZ_LIMIT;
    case KILLS: return t.a>=1 && t.a<=999;
    case DAMAGED: return side(t.a) && t.b>=1 && t.b<=100;
    case SWITCH: return bit(t);
    case ELAPSED: return t.a>=1 && t.a<=3600;
    case OCCUPIED: return region(t);
    default: return 0;
    }
}
static int action_ok(bwDesign_t const *d,bwTerm_t t) {
    switch (t.op) {
    case OBJECTIVE: case COMPLETE: case MESSAGE: return 1;
    case AWARD: return t.a>=1 && t.a<=9999;
    case REINFORCE:
        return side(t.a%10) && t.a/10>=1 && t.a/10<=6 && type(d,t.b) && d->types[t.b].speed && cell(t.c);
    case MARCH: return side(t.a) && cell(t.b);
    case SET_SWITCH: return bit(t);
    case END: return side(t.a);
    default: return 0;
    }
}

int bw_valid_rules(bwDesign_t const *d) {
    for (int i=0;i<d->rule_count;i++) {
        bwRule_t const *r=d->rules+i;
        if (!r->nactions || !event_ok(d,r->event) || (r->event.op==RISING && !r->nchecks)) return 0;
        for (int j=0;j<r->nchecks;j++) if (!check_ok(d,r->checks[j])) return 0;
        for (int j=0;j<r->nactions;j++) if (!action_ok(d,r->actions[j])) return 0;
    }
    return 1;
}

/* Serial numbers distinguish a new arrival from a destroyed occupant in a recycled slot. */
static int area(bwState_t const *s,bwTerm_t t,int *inside) {
    int found=0;
    for (int i=3;i<BZ_SLOTS;i++) {
        bwUnit_t const *u=s->units+i;
        float dx=u->x-(t.b%BW_COLS+.5f-BW_COLS/2),dy=u->y-(t.b/BW_COLS+.5f-BW_ROWS/2);
        int here=u->team==t.a && u->hp>0 && plans[u->kind].speed && dx*dx+dy*dy<=t.c*t.c;
        if (here && (!inside || inside[i]!=u->serial)) found=1;
        if (inside) inside[i]=here ? u->serial : 0;
    }
    return found;
}

static int satisfied(bwState_t const *s,bwTerm_t t) {
    switch (t.op) {
    case HOLDER: return s->held==t.a;
    case BALANCE: return s->credits>=t.a;
    case MINIMUM: case MAXIMUM: {
        int count=0;
        for (int i=3;i<BZ_SLOTS;i++) {
            bwUnit_t const *u=s->units+i;
            if (u->team==t.a && u->kind==t.b && u->hp>0) count++;
        }
        return t.op==MINIMUM ? count>=t.c : count<=t.c;
    }
    case KILLS: return s->kills>=t.a;
    case DAMAGED: return 100*s->units[t.a].hp<t.b*s->units[t.a].max_hp;
    case SWITCH: return ((s->flags>>(t.a-1))&1)==t.b;
    case ELAPSED: return s->tick>=t.a*10;
    case OCCUPIED: return area(s,t,NULL);
    default: return 0;
    }
}
static int matches(bwState_t const *s,bwRule_t const *r) {
    if (!r->nchecks) return 1;
    int any=!!(r->flags&ANY);
    for (int j=0;j<r->nchecks;j++) if (satisfied(s,r->checks[j])==any) return any;
    return !any;
}

static int triggered(bwState_t *s,int i,bwTerm_t t,int pass) {
    switch (t.op) {
    case START: return !s->tick;
    case AT: return s->tick==10*t.a;
    case EVERY: return s->tick && !(s->tick%(10*t.a));
    case CAPTURE: return s->held==t.a && s->prior_held!=t.a;
    case ENTER: return area(s,t,s->inside[i]);
    case THRESHOLD: return s->kills>=t.a && s->prior_kills<t.a;
    case LOST: return s->lost[t.a]&(1<<t.b);
    case TRAINED: return s->trained==t.a;
    case RISING: {
        int rising=pass && !s->previous[i];
        s->previous[i]=pass;
        return rising;
    }
    default: return 0;
    }
}

static void execute(bwState_t *s,int i,int j,bwTerm_t t) {
    int id=1+i*BW_ACTIONS+j;
    switch (t.op) {
    case OBJECTIVE: s->goal=id; s->done=0; break;
    case COMPLETE: s->done=!!s->goal; break;
    case MESSAGE: s->notes[s->messages++]=id; break;
    case AWARD: bw_credit(s,t.a); break;
    case REINFORCE:
        for (int n=0;n<t.a/10;n++) {
            if (!bw_deploy(t.a%10,t.b,t.c)) s->missed[i]++;
        }
        break;
    case MARCH: bw_advance(t.a,t.b); break;
    case SET_SWITCH:
        if (t.b) s->flags|=1<<(t.a-1);
        else s->flags&=~(1<<(t.a-1));
        break;
    case END: s->ending=id; s->winner=t.a; break;
    }
}

void bw_triggers(bwState_t *s,bwDesign_t const *d) {
    for (int i=0;i<d->rule_count && !s->winner;i++) {
        bwRule_t const *r=d->rules+i;
        if (!(r->flags&ENABLED) || ((r->flags&ONCE) && s->fires[i])) continue;
        int pass=matches(s,r);
        /* Sample edge events even when conditions fail. Effects are visible to later rules immediately. */
        if (!triggered(s,i,r->event,pass) || !pass) continue;
        s->fires[i]++;
        s->last[i]=s->tick;
        for (int j=0;j<r->nactions && !s->winner;j++) execute(s,i,j,r->actions[j]);
    }
    s->prior_held=s->held;
    s->prior_kills=s->kills;
    s->trained=s->lost[1]=s->lost[2]=0;
}
