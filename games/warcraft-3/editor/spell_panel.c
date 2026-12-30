/* The diagram and inspector edit the same draft. Only Apply or Test commits
 * the complete graph to the map document as one undoable operation. */
#include "spell_panel.h"
#include "media.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { BASE=0x101820, GRID=0x141f28, CARD=0x1c2a35, FIELD=0x263846, EDGE=0x3b5261,
       LIGHT=0xf1f5f6, DIM=0xadc0cb, GOLD=0xf6c574, MINT=0x7edac1, WARN=0xff9987,
       HOVER=0x334c5b, SELECT=0x324650, LAVENDER=0xc6aeff, BLUE=0x81caff, WIRE=0x597482 };
/* Button is the root. All remaining node numbers match the map's typed pools. */
enum { BUTTON=ORE_MODULES };
enum { CLOSE=1, APPLY, PLAY, CANCEL, NAME, TIP, TEMPLATE, SHARE, LOCAL, BACK, FORWARD,
       CLEAR, UP, DOWN, DUPLICATE, FIX, NEXT, BLANK, SLOT=20, NODE=30, ROW=40, ICON=50,
       PRESET=60, COPY=70, LINK=80, PICK=90, FIELD_CMD=110, WIRING=200, ARRANGE, RESET_WIRES, ADD_EFFECT,
       IMPORT_ICON, IMPORT_SHOT, IMPORT_HIT, PASTE_PATH, USE_STOCK, BROWSE };
enum { NORMAL, TEMPLATES, REUSE, OPTIONS, INPUT, DISCARD, IMPORT_ART };
typedef struct { SDL_Rect rect; int cmd; } hit_t;
typedef struct {
    const char *title;
    uint8_t *value;
    const char **list;
    int low, high, scale; /* Negative scale means tenths of a second. */
} property_t;

/* The history is local to this modal. A text edit is a single transition. */
static struct {
    SDL_Renderer *renderer;
    oreBook_t book, history[HISTORY], initial;
    int cursor, end, slot, part, row, modal, hover_x, hover_y, count, fields;
    hit_t hit[90];
    property_t field[16], edit;
    char input[64], *text;
    bool selected;
    int capacity;
    const char *data;
    bool wiring, loop;
    int moving, source, dx, dy, role;
    char error[ERROR_SIZE];
} panel;
static const char *binds[]={"Disabled","Heroes","Ranged units","Melee units","Workers","Mana users"};
static const char *aims[]={"Unit","Point","Self"};
static const char *relations[]={"Enemies","Allies","Any side"};
static const char *delivery[]={"Instant","Homing","Ballistic","Intercept"};
static const char *missiles[]={"Fireball","Farseer orb","Lightning bolt"};
static const char *impacts[]={"Fire burst","Flame strike","Healing wave","Thunder clap"};
static const char *layers[]={"Ground + air","Ground","Air"};
static const char *actions[]={"Empty","Damage","Heal","Stun","Burn mana","Restore mana"};
static const char *scopes[]={"Primary","Caster","Area","Chain"};
static const char *conditions[]={"Always","Injured","HP below 50%","Full HP","Has mana",
                                 "Missing mana","Stunned","Hero","Non-hero"};
static const char *keys[]={"Q","W","E","R"};
static const char *parts[]={"Casting","Targets","Effects","Visuals","Button"};
static const int colors[]={BLUE,MINT,GOLD,LAVENDER,GOLD};
static const int next_part[]={ORE_EFFECTS,ORE_CAST,ORE_VISUAL,BUTTON,ORE_TARGET};
static const char *examples[]={"Follow a unit, hit and stun","Burst four times at a point",
                               "Chain between injured allies","Hit the first enemy in a line"};

static oreNode_t *node(void) { return &panel.book.node[panel.slot]; }
static oreSpell_t *part(int p) { return &panel.book.spell[node()->ref[p]]; }
static oreStep_t *step(void) { return &part(ORE_EFFECTS)->step[panel.row]; }

static oreGraph_t *graph(void) { return &panel.book.graph[node()->ref[ORE_EFFECTS]]; }
static oreMedia_t *asset(int role) {
    int slot=role==ORE_ICON ? panel.slot : node()->ref[ORE_VISUAL];
    return &panel.book.media[slot][role];
}

static void button_icon(SDL_Rect box, int slot) {
    const oreMedia_t *icon=&panel.book.media[slot][ORE_ICON];
    if (*icon->file) imported_icon(box,icon,slot);
    else spell_icon(box,panel.book.spell[slot].art);
}

void spells_open(const oreBook_t *book, const char *data) {
    memset(&panel,0,sizeof(panel));
    panel.data=data;
    panel.moving=panel.source=-1;
    panel.book=*book;
    ore_upgrade(&panel.book);
    if (!ore_present(book)) {
        /* Preview templates on a fresh project without assigning any command. */
        for (int i=0;i<ORE_SLOTS;i++) {
            ore_preset(&panel.book,i,i);
            panel.book.spell[i].bind=ORE_OFF;
        }
        panel.modal=TEMPLATES;
    }
    panel.part=ORE_EFFECTS;
    panel.initial=panel.book;
    SDL_StopTextInput();
}

const oreBook_t *spells_draft(void) { return &panel.book; }

static void remember(const oreBook_t *before) {
    if (!memcmp(before,&panel.book,sizeof(*before))) return;
    if (panel.cursor==HISTORY) {
        memmove(panel.history,panel.history+1,(HISTORY-1)*sizeof(*before));
        panel.cursor--;
    }
    panel.history[panel.cursor++]=*before;
    panel.end=panel.cursor;
}

static void history(bool redo) {
    if (redo ? panel.cursor==panel.end : !panel.cursor) return;
    int i=redo ? panel.cursor++ : --panel.cursor;
    oreBook_t swap=panel.history[i];
    panel.history[i]=panel.book;
    panel.book=swap;
}

static void clipped(SDL_Rect r, int face, int color, const char *text) {
    SDL_RenderSetClipRect(panel.renderer,&r);
    label(r.x,r.y+(r.h-20)/2,face,color,text);
    SDL_RenderSetClipRect(panel.renderer,NULL);
}

static bool hit(int cmd, SDL_Rect r) {
    if (!cmd) return false;
    SDL_assert(panel.count<(int)SDL_arraysize(panel.hit));
    panel.hit[panel.count++]=(hit_t){r,cmd};
    return SDL_PointInRect(&(SDL_Point){panel.hover_x,panel.hover_y},&r);
}

static void control(int cmd, SDL_Rect r, const char *text, bool active) {
    bool hot=hit(cmd,r);
    int bg=active ? SELECT : hot ? HOVER : FIELD;
    int fg=!cmd ? 0x8297a5 : active ? GOLD : LIGHT;
    if (cmd==APPLY) { bg=hot ? 0xffdd99 : GOLD; fg=BASE; }
    fill(r,bg);
    outline(r,active || cmd==APPLY ? GOLD : hot ? DIM : EDGE);
    clipped((SDL_Rect){r.x+11,r.y,r.w-13,r.h},BOLD,fg,text);
}

static void format_value(const property_t *p, char *out) {
    if (p->list) snprintf(out,48,"%s",p->list[*p->value]);
    else if (p->scale<0) snprintf(out,48,"%.1f",*p->value/10.0);
    else snprintf(out,48,"%d",*p->value*p->scale);
}

/* The value opens the full set of choices or an exact numeric entry.
 * Steppers remain available for one-click tuning. */
static void field(int y, property_t p) {
    int cmd=FIELD_CMD+panel.fields*3;
    panel.field[panel.fields++]=p;
    char value[48];
    format_value(&p,value);
    if ((p.list==missiles && *asset(ORE_SHOT)->file) || (p.list==impacts && *asset(ORE_HIT)->file))
        strcpy(value,"Imported model");
    label(705,y+8,BODY,DIM,p.title);
    if (p.list) {
        control(cmd,(SDL_Rect){867,y,270,36},value,false);
        label(1110,y+7,BOLD,MINT,"v");
    } else {
        control(cmd+1,(SDL_Rect){867,y,40,36},"-",false);
        control(cmd,(SDL_Rect){910,y,184,36},value,false);
        if (p.scale<0) label(1059,y+8,BODY,DIM,"s");
        control(cmd+2,(SDL_Rect){1097,y,40,36},"+",false);
    }
}

#define CHOICE(y,title,ptr,list) field(y,(property_t){title,ptr,list,0,SDL_arraysize(list)-1,0})
#define NUMBER(y,title,ptr,lo,hi,scale) field(y,(property_t){title,ptr,NULL,lo,hi,scale})

static void amount(const oreStep_t *e, char *buf) {
    if (e->kind==ORE_STUN) snprintf(buf,24,"%.1f s",e->power/10.0);
    else snprintf(buf,24,"%d",e->power);
}

/* Positions are independent of execution order. Move only the preview during
 * a drag, then commit the coordinates in one undo step on release. */
enum { SOURCE=ORE_STEPS, NODE_W=174, NODE_H=76 };
static SDL_Rect box_for(int i) {
    static const SDL_Point start[]={{56,379},{456,379},{256,549},{56,549},{456,549},{256,227}};
    oreGraph_t *g=graph();
    SDL_Rect r={start[i].x,start[i].y,NODE_W,NODE_H};
    if (g->x[i] && g->y[i]) {
        r.x=36+4*SDL_min(g->x[i],111);
        r.y=211+4*SDL_min(g->y[i],94);
    }
    if (panel.moving==i) {
        r.x=SDL_clamp(panel.hover_x-panel.dx,40,480);
        r.y=SDL_clamp(panel.hover_y-panel.dy,215,587);
    }
    return r;
}

static int incoming(int i) { return graph()->wired ? graph()->prev[i] : ORE_ROOT; }

static void connect_effect(int from, int to) {
    oreGraph_t next=*graph();
    if (!next.wired) {
        next.wired=1;
        for (int i=0;i<ORE_STEPS;i++)
            if (part(ORE_EFFECTS)->step[i].kind) next.prev[i]=ORE_ROOT;
    }
    if (from<0) next.prev[to]=0;
    else if (from==SOURCE) next.prev[to]=ORE_ROOT;
    else {
        /* Check ancestors even when another part of the draft is disconnected. */
        int seen=1<<from;
        for (int i=0;i<ORE_STEPS;i++)
            for (int j=0;j<ORE_STEPS;j++) if (seen&(1<<j)) seen|=next.prev[j];
        if (seen&(1<<to)) {
            panel.loop=true;
            return;
        }
        next.prev[to]=(next.prev[to]&~ORE_ROOT)^(1<<from);
    }
    *graph()=next;
    panel.row=to;
}

static void cable(int from, int x, int y, int color) {
    SDL_Rect r=box_for(from);
    int x0=r.x+NODE_W/2, y0=r.y+NODE_H;
    int bend=SDL_clamp(abs(y-y0)/2+36,60,170);
    int middle=x0<x ? SDL_min(x0,x)-112 : SDL_max(x0,x)+112;
    SDL_Point line[41];
    for (int i=0;i<=40;i++) {
        double t=i/40.0, u=1-t, f=t*t*(3-2*t);
        double horizontal=x0+(x-x0)*f;
        if (y<=y0 && abs(x0-x)<NODE_W) horizontal+=(middle-x0)*16*t*t*u*u;
        line[i]=(SDL_Point){(int)horizontal,(int)(y0+(y-y0)*f+3*bend*u*t*(u-t))};
    }
    SDL_SetRenderDrawColor(panel.renderer,color>>16,color>>8,color,255);
    static const SDL_Point shifts[]={{1,0},{-2,0},{1,-1},{0,2},{0,0}};
    for (int d=0;d<5;d++) {
        SDL_RenderDrawLines(panel.renderer,line,41);
        for (int i=0;i<=40;i++) {
            line[i].x+=shifts[d].x;
            line[i].y+=shifts[d].y;
        }
    }
    for (int i=0;i<7;i++) fill((SDL_Rect){x-i,y-8-i,2*i+1,1},color);
}

static void port(int x, int y, int color) {
    fill((SDL_Rect){x-8,y-8,17,17},BASE);
    outline((SDL_Rect){x-8,y-8,17,17},color);
    fill((SDL_Rect){x-4,y-4,9,9},color);
}

static void draw_wires(const oreSpell_t *s) {
    orePlan_t plan;
    bool ready=!ore_plan(s,graph(),&plan), room=false;
    fill((SDL_Rect){24,145,639,627},GRID);
    label(42,164,BOLD,LIGHT,"Effect wiring");
    control(ARRANGE,(SDL_Rect){233,155,103,38},"Tidy up",false);
    control(RESET_WIRES,(SDL_Rect){344,155,148,38},"Reset wires",false);
    SDL_Rect clip={25,199,636,485};
    SDL_RenderSetClipRect(panel.renderer,&clip);
    for (int y=205;y<679;y+=17)
        for (int x=34;x<659;x+=17) fill((SDL_Rect){x,y,2,2},0x293d49);
    for (int i=0;i<ORE_STEPS;i++) {
        if (!s->step[i].kind) { room=true; continue; }
        SDL_Rect r=box_for(i);
        for (int j=0;j<=SOURCE;j++)
            if (incoming(i)&(1<<j)) cable(j,r.x+NODE_W/2,r.y,i==panel.row ? GOLD : MINT);
    }
    if (panel.source>=0) cable(panel.source,panel.hover_x,panel.hover_y,BLUE);
    SDL_RenderSetClipRect(panel.renderer,NULL);
    control(room ? ADD_EFFECT : 0,(SDL_Rect){500,155,144,38},"+ Add effect",false);
    for (int i=SOURCE;i>=0;i--) {
        bool root=i==SOURCE;
        if (!root && !s->step[i].kind) continue;
        SDL_Rect r=box_for(i);
        bool hot=SDL_PointInRect(&(SDL_Point){panel.hover_x,panel.hover_y},&r);
        bool selected=i==panel.row;
        int tint=root ? BLUE : !incoming(i) ? WARN : selected ? GOLD : MINT;
        fill(r,selected ? SELECT : hot ? HOVER : CARD);
        outline(r,tint);
        if (root) {
            label(r.x+15,r.y+12,BOLD,BLUE,"Impact");
            label(r.x+15,r.y+42,BODY,LIGHT,"Start at 0.0 s");
        } else {
            char title[64], value[24];
            const oreStep_t *e=s->step+i;
            amount(e,value);
            snprintf(title,sizeof(title),"%d   %s",i+1,actions[e->kind]);
            label(r.x+12,r.y+11,BOLD,tint,title);
            if (e->repeat>1) {
                size_t len=strlen(value);
                snprintf(value+len,sizeof(value)-len," x%d",e->repeat);
            }
            if (ready) snprintf(title,sizeof(title),"%s  /  %.1f s",value,plan.start[i]/10.0);
            else snprintf(title,sizeof(title),"%s",incoming(i) ? value : "Needs input");
            clipped((SDL_Rect){r.x+12,r.y+41,156,20},BODY,LIGHT,title);
            port(r.x+NODE_W/2,r.y,incoming(i) ? MINT : WARN);
        }
        port(r.x+NODE_W/2,r.y+NODE_H,panel.source==i ? BLUE : GOLD);
    }
    fill((SDL_Rect){42,683,602,1},EDGE);
    if (panel.loop) label(42,699,BOLD,WARN,"That would create a loop. Use Pulses to repeat.");
    else if (panel.source>=0) label(42,699,BOLD,BLUE,"Choose a top socket to connect. Esc cancels.");
    else label(42,699,BOLD,LIGHT,"Drag a card to move it. Wire from gold to green.");
    label(42,733,BODY,DIM,"Repeat a wire to remove it. Right-click an input to clear it.");
}

static bool wiring_event(const SDL_MouseButtonEvent *e) {
    if (e->button!=SDL_BUTTON_LEFT && e->button!=SDL_BUTTON_RIGHT) return false;
    bool up=e->type==SDL_MOUSEBUTTONUP, right=e->button==SDL_BUTTON_RIGHT;
    int x=e->x, y=e->y;
    panel.hover_x=x;
    panel.hover_y=y;
    if (up && panel.moving>=0) {
        int i=panel.moving;
        SDL_Rect r=box_for(i);
        panel.moving=-1;
        SDL_Rect old=box_for(i);
        if (abs(r.x-old.x)+abs(r.y-old.y)>3) {
            graph()->x[i]=(r.x-36+2)/4;
            graph()->y[i]=(r.y-211+2)/4;
        }
        return true;
    }
    if (up && panel.source<0) return false;
    if (!up) panel.loop=false;
    for (int i=0;i<=SOURCE;i++) {
        if (i!=SOURCE && !part(ORE_EFFECTS)->step[i].kind) continue;
        SDL_Rect r=box_for(i);
        bool socket=abs(x-r.x-NODE_W/2)<=15;
        bool body=SDL_PointInRect(&(SDL_Point){x,y},&r);
        if (i!=SOURCE && ((socket && abs(y-r.y)<=15) || (body && panel.source>=0 && panel.source!=i))) {
            if (right || panel.source>=0) connect_effect(right ? -1 : panel.source,i);
            else panel.row=i;
            panel.source=-1;
            return true;
        }
        if (up || right) continue;
        if (socket && abs(y-r.y-NODE_H)<=15) {
            panel.source=i;
            return true;
        }
        if (body) {
            panel.moving=i;
            panel.dx=x-r.x;
            panel.dy=y-r.y;
            if (i!=SOURCE) panel.row=i;
            return true;
        }
    }
    if (!up) panel.source=-1;
    return false;
}

/* A visible link lists all other command keys affected by edits. */
static bool shared_keys(int p, char *buf) {
    buf[0]=0;
    if (p==BUTTON) return false;
    int mask=ore_users(&panel.book,node()->ref[p],p) & ~(1<<panel.slot);
    for (int i=0;i<ORE_SLOTS;i++)
        if (mask&(1<<i)) {
            if (*buf) strcat(buf,", ");
            strcat(buf,keys[i]);
        }
    return mask!=0;
}

static void block(int p, SDL_Rect r) {
    char other[16];
    bool hot=hit(NODE+p,r), active=panel.part==p;
    int tint=colors[p];
    fill(r,active ? SELECT : hot ? HOVER : CARD);
    outline(r,active ? tint : hot ? DIM : EDGE);
    fill((SDL_Rect){r.x,r.y,4,r.h},tint);
    label(r.x+17,r.y+12,BOLD,tint,parts[p]);
    if (shared_keys(p,other)) {
        int x=label(r.x+128,r.y+12,BODY,MINT,"+ ");
        label(x,r.y+12,BOLD,MINT,other);
    }
}

static void wire(int x, int y, int h) {
    fill((SDL_Rect){x-1,y,3,h},WIRE);
    for (int d=0;d<6;d++) fill((SDL_Rect){x-d,y+h-d-4,2*d+1,1},MINT);
}

static void draw_graph(const oreSpell_t *s) {
    char buf[112];
    oreLook_t look=ore_look(&panel.book,panel.slot);
    fill((SDL_Rect){24,145,639,627},GRID);
    for (int y=203;y<753;y+=17)
        for (int x=34;x<659;x+=17) fill((SDL_Rect){x,y,2,2},0x233440);
    label(43,161,BOLD,LIGHT,"Ability flow");
    label(347,161,BODY,DIM,"Select a block to edit its settings");
    wire(171,307,50);
    wire(171,472,50);
    fill((SDL_Rect){297,592,31,3},WIRE);
    fill((SDL_Rect){326,363,3,288},WIRE);
    fill((SDL_Rect){326,362,32,3},WIRE);
    fill((SDL_Rect){326,649,32,3},WIRE);
    fill((SDL_Rect){324,590,7,7},MINT);
    for (int d=0;d<6;d++) {
        fill((SDL_Rect){351-d,363-d,1,2*d+1},GOLD);
        fill((SDL_Rect){351-d,650-d,1,2*d+1},LAVENDER);
    }
    block(BUTTON,(SDL_Rect){44,207,254,100});
    button_icon((SDL_Rect){61,246,46,46},panel.slot);
    clipped((SDL_Rect){120,245,166,22},BOLD,LIGHT,s->name);
    label(120,271,BODY,DIM,binds[s->bind]);
    block(ORE_TARGET,(SDL_Rect){44,357,254,115});
    const char *side=s->aim==ORE_SELF ? "Caster" : s->aim==ORE_POINT && s->delivery!=ORE_LINE ?
                     "Location" : relations[s->relation];
    snprintf(buf,sizeof(buf),"%s   /   %s",aims[s->aim],side);
    label(61,399,BOLD,LIGHT,buf);
    label(61,428,BODY,DIM,layers[s->layer]);
    block(ORE_CAST,(SDL_Rect){44,522,254,140});
    label(61,564,BOLD,LIGHT,delivery[s->delivery]);
    snprintf(buf,sizeof(buf),"%d mana    /    %.1f s cooldown",s->cost,s->cooldown/10.0);
    label(61,593,BODY,DIM,buf);
    snprintf(buf,sizeof(buf),"%d range",s->range*50);
    label(61,619,BODY,DIM,s->aim==ORE_SELF ? "At caster" : buf);

    block(ORE_EFFECTS,(SDL_Rect){357,207,286,349});
    for (int i=0;i<ORE_STEPS;i++) {
        int y=249+60*i;
        const oreStep_t *e=s->step+i;
        bool active=panel.part==ORE_EFFECTS && i==panel.row;
        SDL_Rect box={370,y,261,55};
        bool hot=hit(ROW+i,box);
        fill(box,active ? 0x493e2b : hot ? HOVER : BASE);
        if (active) outline(box,GOLD);
        snprintf(buf,sizeof(buf),"%d",i+1);
        label(382,y+17,BOLD,active ? GOLD : DIM,buf);
        if (!e->kind) {
            label(410,y+17,BODY,active ? GOLD : DIM,"+ Add effect");
            continue;
        }
        char unit[24];
        amount(e,unit);
        snprintf(buf,sizeof(buf),"%s  %s",actions[e->kind],unit);
        label(410,y+5,BOLD,LIGHT,buf);
        if (e->repeat>1) {
            snprintf(buf,sizeof(buf),"x%d",e->repeat);
            label(590,y+5,BOLD,MINT,buf);
        }
        snprintf(buf,sizeof(buf),"%s  /  %s",scopes[e->scope],relations[e->relation]);
        label(410,y+29,BODY,DIM,buf);
    }
    block(ORE_VISUAL,(SDL_Rect){357,585,286,130});
    const char *shot=*asset(ORE_SHOT)->file ? asset(ORE_SHOT)->name : missiles[look.missile];
    const char *hit_name=*asset(ORE_HIT)->file ? asset(ORE_HIT)->name : impacts[look.impact];
    clipped((SDL_Rect){374,625,253,28},BOLD,LIGHT,s->delivery==ORE_INSTANT ? "No projectile" : shot);
    snprintf(buf,sizeof(buf),"Impact    /    %s",hit_name);
    clipped((SDL_Rect){374,658,253,28},BODY,DIM,buf);
    label(44,732,BODY,DIM,graph()->wired ? "Custom timing active. Open Wiring to edit connections." :
          "Effects start at impact. Ties run from top to bottom.");
}

static void edit_effect(void) {
    oreStep_t *e=step();
    CHOICE(254,"Action",&e->kind,actions);
    if (!e->kind) {
        label(705,315,BODY,DIM,"Choose an action to fill this slot.");
        for (int i=1;i<=ORE_RESTORE;i++)
            control(PICK+i,(SDL_Rect){705,305+i*56,432,47},actions[i],false);
        panel.edit=panel.field[0];
        return;
    }
    NUMBER(297,e->kind==ORE_STUN ? "Duration" : "Amount",&e->power,1,255,e->kind==ORE_STUN ? -1 : 1);
    CHOICE(340,"Apply to",&e->scope,scopes);
    CHOICE(383,"Affects",&e->relation,relations);
    CHOICE(426,"Only if",&e->condition,conditions);
    int y=469;
    if (e->scope>=ORE_RADIUS) {
        NUMBER(y,e->scope==ORE_CHAIN ? "Jump range" : "Radius",&e->radius,1,60,25);
        NUMBER(y+43,"Max targets",&e->limit,1,24,1);
        y+=86;
    }
    NUMBER(y,graph()->wired && incoming(panel.row)!=ORE_ROOT ? "After inputs" : "Delay",&e->delay,0,255,-1);
    NUMBER(y+43,"Pulses",&e->repeat,1,10,1);
    if (e->repeat>1) NUMBER(y+86,"Interval",&e->interval,1,255,-1);
    if (y==469) {
        char info[96];
        orePlan_t plan;
        const char *problem=ore_plan(part(ORE_EFFECTS),graph(),&plan);
        double first=plan.start[panel.row]/10.0;
        if (problem) snprintf(info,sizeof(info),"Check the connections in Wiring.");
        else if (e->repeat>1) {
            double last=first+(e->repeat-1)*e->interval/10.0;
            snprintf(info,sizeof(info),"First pulse at %.1f s. Last pulse at %.1f s.",first,last);
        } else if (first) snprintf(info,sizeof(info),"Starts %.1f seconds after impact.",first);
        else snprintf(info,sizeof(info),"Runs once on impact.");
        label(705,618,BOLD,MINT,info);
        if (e->condition!=ORE_ALWAYS) label(705,653,BODY,DIM,"Checks the condition before each hit.");
        else if (e->scope==ORE_PRIMARY) label(705,653,BODY,DIM,"Primary is the unit hit by the spell.");
        else label(705,653,BODY,DIM,"Caster is the unit using this ability.");
    }
    bool room=false;
    for (int i=0;i<ORE_STEPS;i++)
        if (!part(ORE_EFFECTS)->step[i].kind) room=true;
    control(panel.row ? UP : 0,(SDL_Rect){705,711,65,37},"Up",false);
    control(panel.row+1<ORE_STEPS ? DOWN : 0,(SDL_Rect){779,711,84,37},"Down",false);
    control(room ? DUPLICATE : 0,(SDL_Rect){872,711,148,37},"Duplicate",false);
    control(CLEAR,(SDL_Rect){1029,711,108,37},"Remove",false);
}

static void inspector(oreSpell_t *s) {
    char title[80], other[16];
    int p=panel.part;
    fill((SDL_Rect){681,145,479,627},CARD);
    if (p==ORE_EFFECTS) snprintf(title,sizeof(title),"Effect %d",panel.row+1);
    else snprintf(title,sizeof(title),"%s",parts[p]);
    label(705,162,TITLE,colors[p],title);
    if (p!=BUTTON) {
        control(SHARE,(SDL_Rect){1002,160,135,37},"Reuse from...",false);
        if (shared_keys(p,other)) {
            snprintf(title,sizeof(title),"Also edits %s",other);
            label(705,209,BOLD,MINT,title);
            control(LOCAL,(SDL_Rect){965,204,172,35},"Make independent",false);
        } else label(705,209,BODY,DIM,p==ORE_EFFECTS ? "Reuse shares or copies the full effect list." :
                         "Reuse this part from another ability.");
    }
    fill((SDL_Rect){705,243,432,1},EDGE);
    if (p==ORE_EFFECTS) { edit_effect(); return; }
    if (p==BUTTON) {
        label(705,209,BODY,DIM,"This button belongs only to the selected slot.");
        label(705,264,BOLD,DIM,"Name");
        control(NAME,(SDL_Rect){705,293,432,42},s->name[0] ? s->name : "Enter a name",false);
        CHOICE(354,"Grant to",&panel.book.spell[panel.slot].bind,binds);
        oreMedia_t *icon=asset(ORE_ICON);
        clipped((SDL_Rect){705,411,235,37},BOLD,*icon->file ? MINT : DIM,*icon->file ? icon->name : "Command icon");
        control(IMPORT_ICON,(SDL_Rect){950,407,187,37},*icon->file ? "Replace icon..." : "Import icon...",false);
        for (int i=0;i<4;i++) {
            int x=705+i*110;
            control(ICON+i,(SDL_Rect){x,453,99,84},"",!(*icon->file) && i==s->art);
            spell_icon((SDL_Rect){x+16,462,66,66},i);
        }
        label(705,567,BOLD,DIM,"Tooltip");
        control(TIP,(SDL_Rect){705,597,432,42},*node()->tip ? node()->tip : "Automatic description",false);
        label(705,653,BODY,DIM,"Clear the text to use current spell values.");
    } else if (p==ORE_CAST) {
        oreSpell_t *c=part(p);
        CHOICE(261,"Delivery",&c->delivery,delivery);
        NUMBER(315,"Mana cost",&c->cost,0,255,1);
        NUMBER(369,"Cooldown",&c->cooldown,0,255,-1);
        if (s->aim!=ORE_SELF) NUMBER(423,"Range",&c->range,1,60,50);
        if (c->delivery!=ORE_INSTANT) NUMBER(477,"Speed",&c->speed,1,60,100);
        if (c->delivery==ORE_ARC) NUMBER(531,"Arc height",&c->arc,0,40,25);
        static const char *help[]={"Takes effect immediately.","Follows the original unit as it moves.",
            "Flies to the location chosen at launch.","Hits the first eligible unit in its path."};
        label(705,593,BOLD,MINT,help[c->delivery]);
        label(705,632,BODY,DIM,"Use zero mana for units without a mana pool.");
    } else if (p==ORE_TARGET) {
        oreSpell_t *t=part(p);
        CHOICE(261,"Cast on",&t->aim,aims);
        if (s->aim==ORE_UNIT || s->delivery==ORE_LINE) CHOICE(315,"Target side",&t->relation,relations);
        CHOICE(369,"Unit layer",&t->layer,layers);
        label(705,454,BOLD,MINT,"Who receives the effect?");
        label(705,492,BODY,DIM,"Each effect has its own Affects and Only if rules.");
        if (s->aim==ORE_POINT) {
            label(705,536,BODY,LIGHT,"For a point, use Area, Chain or Caster.");
            label(705,566,BODY,LIGHT,"Intercept can also hit a primary unit.");
        } else if (s->aim==ORE_SELF) {
            label(705,536,BODY,LIGHT,"Self uses instant casting. For a self buff,");
            label(705,566,BODY,LIGHT,"choose Caster and Allies on the effect.");
        } else label(705,536,BODY,LIGHT,"Primary means the unit you clicked.");
    } else {
        oreLook_t *v=&panel.book.node[node()->ref[p]].look;
        CHOICE(261,"Projectile",&v->missile,missiles);
        CHOICE(315,"Impact",&v->impact,impacts);
        if (s->delivery==ORE_INSTANT)
            label(705,377,BOLD,GOLD,"Instant casts skip the projectile.");
        for (int i=ORE_SHOT;i<=ORE_HIT;i++) {
            int y=418+88*(i-ORE_SHOT);
            oreMedia_t *item=asset(i);
            label(705,y,BOLD,MINT,i==ORE_SHOT ? "Projectile model" : "Impact model");
            clipped((SDL_Rect){705,y+27,250,28},BODY,LIGHT,*item->file ? item->name : "Built-in");
            control(IMPORT_ICON+i,(SDL_Rect){965,y+6,172,42},*item->file ? "Replace..." : "Import MDX...",false);
        }
        label(705,607,BODY,DIM,"Choose a built-in above to remove an import.");
        label(705,638,BODY,DIM,"Test the models in your map with F5.");
    }
    snprintf(title,sizeof(title),"Next    /    %s   >",parts[next_part[p]]);
    control(NEXT,(SDL_Rect){705,711,432,37},title,false);
}

/* Reject off-grid entries instead of rounding or silently changing units. */
static int number_input(void) {
    property_t *p=&panel.edit;
    char *end;
    double value=strtod(panel.input,&end);
    if (end==panel.input || *end || !isfinite(value)) return -1;
    double n=p->scale<0 ? value*10 : value/p->scale;
    if (n<p->low || n>p->high || fabs(n-round(n))>1e-6) return -1;
    return (int)round(n);
}

static void draw_input(void) {
    char text[128];
    property_t *p=&panel.edit;
    bool valid=panel.text || number_input()>=0;
    label(705,170,TITLE,LIGHT,p->title);
    fill((SDL_Rect){705,243,432,104},BASE);
    outline((SDL_Rect){705,243,432,104},valid ? GOLD : WARN);
    /* Keep a long tooltip visible during entry, including its insertion point. */
    for (int i=0;i<3;i++) {
        if (i*22>(int)strlen(panel.input)) break;
        snprintf(text,sizeof(text),"%.22s",panel.input+i*22);
        int x=label(718,255+i*28,BOLD,panel.selected ? MINT : LIGHT,text);
        if (strlen(text)<22) label(x+1,255+i*28,BOLD,GOLD,"|");
    }
    if (panel.text) snprintf(text,sizeof(text),"Up to %d characters. Enter to confirm.",panel.capacity-1);
    else if (p->scale<0) snprintf(text,sizeof(text),"%.1f to %.1f seconds in 0.1 s steps",p->low/10.0,p->high/10.0);
    else snprintf(text,sizeof(text),"%d to %d in steps of %d",p->low*p->scale,p->high*p->scale,p->scale);
    label(705,378,BODY,valid ? DIM : WARN,text);
    control(CLOSE,(SDL_Rect){705,453,195,43},"Cancel   Esc",false);
    control(valid ? PICK : 0,(SDL_Rect){923,453,214,43},"Done   Enter",valid);
}

static void summary(int slot, char *buf) {
    oreSpell_t s=ore_resolve(&panel.book,slot);
    oreLook_t v=ore_look(&panel.book,slot);
    if (panel.part==ORE_CAST)
        snprintf(buf,100,"%s   /   %d mana   /   %.1f s",delivery[s.delivery],s.cost,s.cooldown/10.0);
    if (panel.part==ORE_TARGET)
        snprintf(buf,100,"%s   /   %s   /   %s",aims[s.aim],relations[s.relation],layers[s.layer]);
    if (panel.part==ORE_VISUAL) {
        oreMedia_t *m=panel.book.media[panel.book.node[slot].ref[ORE_VISUAL]];
        snprintf(buf,100,"%s   /   %s",*m[ORE_SHOT].file ? m[ORE_SHOT].name : missiles[v.missile],
                 *m[ORE_HIT].file ? m[ORE_HIT].name : impacts[v.impact]);
    }
    if (panel.part==ORE_EFFECTS) {
        buf[0]=0;
        for (int i=0;i<ORE_STEPS;i++) {
            oreStep_t *e=s.step+i;
            if (!e->kind) continue;
            char unit[24];
            amount(e,unit);
            size_t used=strlen(buf);
            snprintf(buf+used,100-used,"%s%s %s",used ? ", " : "",actions[e->kind],unit);
        }
        if (!*buf) strcpy(buf,"No effects");
    }
}

/* Overlay replaces the inspector and owns every hit target until dismissed. */
static void overlay(void) {
    panel.count=0;
    char buf[100];
    if (panel.modal==INPUT) { draw_input(); return; }
    control(CLOSE,(SDL_Rect){1032,161,105,37},"Back",false);
    if (panel.modal==IMPORT_ART) {
        static const char *titles[]={"Import icon","Import projectile","Import impact"};
        bool icon=panel.role==ORE_ICON;
        label(705,165,TITLE,GOLD,titles[panel.role]);
        fill((SDL_Rect){705,237,432,128},BASE);
        outline((SDL_Rect){705,237,432,128},MINT);
        label(728,262,BOLD,MINT,icon ? "Drop a PNG, TGA or BLP1 image here" : "Drop a classic MDX model here");
        label(728,311,BODY,DIM,icon ? "Up to 1024 x 1024 pixels, 8 MiB" : "Version 800, up to 8 MiB");
#ifdef _WIN32
        control(BROWSE,(SDL_Rect){705,385,150,44},"Browse...",false);
        control(PASTE_PATH,(SDL_Rect){868,385,269,44},"Paste file path    Ctrl+V",false);
#else
        control(PASTE_PATH,(SDL_Rect){705,385,432,44},"Paste file path    Ctrl+V",false);
#endif
        if (!icon) label(705,468,BODY,DIM,"Keep custom textures beside the model.");
        label(705,500,BODY,DIM,"Saving embeds a copy in the map.");
        if (*asset(panel.role)->file)
            control(USE_STOCK,(SDL_Rect){705,553,432,40},"Remove import and use built-in",false);
        if (*panel.error) {
            for (int i=0;i<4 && i*28<strlen(panel.error);i++) {
                snprintf(buf,sizeof(buf),"%.28s",panel.error+i*28);
                label(705,614+i*29,BOLD,WARN,buf);
            }
        }
    } else if (panel.modal==DISCARD) {
        label(705,165,TITLE,WARN,"Discard changes?");
        label(705,236,BODY,DIM,"Your changes have not been applied to the map.");
        control(CANCEL,(SDL_Rect){705,293,430,45},"Discard draft",false);
    } else if (panel.modal==OPTIONS) {
        label(705,165,TITLE,LIGHT,panel.edit.title);
        for (int i=panel.edit.low;i<=panel.edit.high;i++)
            control(PICK+i,(SDL_Rect){705,227+i*56,432,45},panel.edit.list[i],i==*panel.edit.value &&
                    !(panel.edit.list==missiles && *asset(ORE_SHOT)->file) &&
                    !(panel.edit.list==impacts && *asset(ORE_HIT)->file));
    } else if (panel.modal==TEMPLATES) {
        label(705,165,TITLE,GOLD,"Start from a template");
        snprintf(buf,sizeof(buf),"Replace %s only. Shared parts will be detached.",keys[panel.slot]);
        label(705,223,BODY,DIM,buf);
        for (int i=0;i<ORE_SLOTS;i++) {
            int y=262+i*104;
            oreBook_t example={0};
            ore_preset(&example,i,i);
            control(PRESET+i,(SDL_Rect){705,y,432,93},"",false);
            spell_icon((SDL_Rect){718,y+15,62,62},i);
            label(797,y+18,BOLD,GOLD,example.spell[i].name);
            label(797,y+51,BODY,LIGHT,examples[i]);
        }
        control(BLANK,(SDL_Rect){705,689,432,50},"+ New ability from scratch",false);
    } else {
        snprintf(buf,sizeof(buf),"Reuse %s",parts[panel.part]);
        label(705,165,TITLE,GOLD,buf);
        label(705,220,BOLD,LIGHT,"Copy once for a separate version.");
        label(705,249,BODY,MINT,"Link to edit both abilities together.");
        int y=295;
        for (int i=0;i<ORE_SLOTS;i++) {
            if (i==panel.slot) continue;
            oreSpell_t *source=panel.book.spell+i;
            button_icon((SDL_Rect){705,y,36,36},i);
            snprintf(buf,sizeof(buf),"%s    %s",keys[i],source->name);
            clipped((SDL_Rect){755,y,380,36},BOLD,LIGHT,buf);
            summary(i,buf);
            clipped((SDL_Rect){705,y+42,432,28},BODY,DIM,buf);
            bool same=node()->ref[panel.part]==panel.book.node[i].ref[panel.part];
            control(COPY+i,(SDL_Rect){705,y+80,205,37},"Copy once",false);
            control(same ? 0 : LINK+i,(SDL_Rect){923,y+80,214,37},same ? "Linked" : "Link",false);
            y+=145;
        }
    }
}

void spells_draw(SDL_Renderer *renderer) {
    panel.renderer=renderer;
    panel.count=panel.fields=0;
    oreSpell_t s=ore_resolve(&panel.book,panel.slot);
    int bad;
    const char *issue=ore_problem(&panel.book,&bad);
    fill((SDL_Rect){0,0,1184,844},BASE);
    label(24,17,TITLE,GOLD,"Ability Editor");
    control(WIRING,(SDL_Rect){199,13,129,39},panel.wiring ? "Guided view" : "Wiring",panel.wiring);
    control(panel.cursor ? BACK : 0,(SDL_Rect){349,13,74,39},"Undo",false);
    control(panel.end>panel.cursor ? FORWARD : 0,(SDL_Rect){430,13,74,39},"Redo",false);
    control(TEMPLATE,(SDL_Rect){525,13,137,39},"Templates",false);
    control(CANCEL,(SDL_Rect){681,13,113,39},"Cancel",false);
    control(issue ? FIX : PLAY,(SDL_Rect){804,13,183,39},"Apply + test   F5",false);
    control(issue ? FIX : APPLY,(SDL_Rect){997,13,163,39},"Apply to map",false);
    for (int i=0;i<ORE_SLOTS;i++) {
        oreSpell_t *item=panel.book.spell+i;
        int x=24+286*i;
        control(SLOT+i,(SDL_Rect){x,70,278,58},"",i==panel.slot);
        button_icon((SDL_Rect){x+7,77,44,44},i);
        label(x+64,89,BOLD,i==panel.slot ? GOLD : DIM,keys[i]);
        clipped((SDL_Rect){x+93,79,178,40},BOLD,item->bind ? LIGHT : DIM,item->bind ? item->name : "Disabled");
    }
    if (panel.wiring) draw_wires(&s);
    else draw_graph(&s);
    if (panel.modal) {
        fill((SDL_Rect){681,145,479,627},CARD);
        overlay();
    } else inspector(&s);
    if (issue) {
        char msg[200];
        snprintf(msg,sizeof(msg),"%s    %s",keys[bad],issue);
        label(25,797,BOLD,WARN,msg);
        if (!panel.modal) control(FIX,(SDL_Rect){963,788,197,38},"Show problem",false);
    } else if (!s.bind) {
        label(25,797,BOLD,GOLD,"Slot disabled");
        label(171,797,BODY,DIM,"Choose a template or select Button and set Grant to.");
    } else {
        label(25,797,BOLD,MINT,"Ready to test");
        label(171,797,BODY,DIM,"Apply updates the map. Ctrl+S saves it from the map view.");
        if (!panel.modal) label(816,797,BODY,DIM,"Click a value to type or choose.");
    }
}

static void close_overlay(void) {
    panel.modal=NORMAL;
    SDL_StopTextInput();
}

static void input(const char *title, char *text, int capacity) {
    panel.modal=INPUT;
    panel.text=text;
    panel.capacity=capacity;
    panel.selected=true;
    if (text) {
        panel.edit.title=title;
        strcpy(panel.input,text);
    } else format_value(&panel.edit,panel.input);
    SDL_StartTextInput();
}

/* Match the current selection rather than remembering pointers across Undo. */
static void set_value(property_t prop, int value) {
    oreStep_t *e=step();
    if (prop.list==missiles) *asset(ORE_SHOT)=(oreMedia_t){0};
    if (prop.list==impacts) *asset(ORE_HIT)=(oreMedia_t){0};
    if (prop.value==&e->kind && !value) {
        oreGraph_t *g=graph();
        g->x[panel.row]=g->y[panel.row]=g->prev[panel.row]=0;
        for (int i=0;i<ORE_STEPS;i++)
            if (g->prev[i]&(1<<panel.row)) {
                g->prev[i]&=~(1<<panel.row);
                if (!g->prev[i]) g->prev[i]=ORE_ROOT;
            }
    }
    if (prop.value==&e->kind && value && !e->kind && graph()->wired) graph()->prev[panel.row]=ORE_ROOT;
    *prop.value=value;
    if (prop.value==&e->kind && !value) *e=(oreStep_t){0};
    if (prop.value==&e->kind && value && !e->power) {
        oreSpell_t *target=part(ORE_TARGET);
        int scope=target->aim==ORE_POINT ? ORE_RADIUS : target->aim==ORE_SELF ? ORE_CASTER : ORE_PRIMARY;
        int side=scope==ORE_CASTER ? ORE_ALLY : target->relation;
        *e=(oreStep_t){value,scope,side,10,8,0,1,5,6,ORE_ALWAYS};
    }
    if (prop.value==&e->repeat && !e->interval) e->interval=5;
    if (prop.value==&e->scope && e->scope>=ORE_RADIUS && !e->radius) e->radius=8;
    if (prop.value==&e->scope && e->scope==ORE_CASTER) e->relation=ORE_ALLY;
}

static void select_property(int cmd) {
    int index=(cmd-FIELD_CMD)/3, mode=(cmd-FIELD_CMD)%3;
    if (index>=panel.fields) return;
    property_t p=panel.field[index];
    if (!mode) {
        panel.edit=p;
        if (p.list) panel.modal=OPTIONS;
        else input(NULL,NULL,12);
    } else {
        int delta=(SDL_GetModState()&KMOD_SHIFT) ? 10 : 1;
        int value=*p.value+(mode==1 ? -delta : delta);
        set_value(p,SDL_clamp(value,p.low,p.high));
    }
}

static void enter_value(void) {
    if (panel.text) {
        memset(panel.text,0,panel.capacity);
        strcpy(panel.text,panel.input);
    } else {
        int value=number_input();
        if (value<0) return;
        set_value(panel.edit,value);
    }
    close_overlay();
}

static void text_input(const char *text) {
    const char *chars=!panel.text ? "0123456789." : panel.text==node()->tip ? ORE_TIP_CHARS : ORE_NAME_CHARS;
    for (const char *c=text;*c;c++) {
        if (!strchr(chars,*c)) continue;
        if (panel.selected) { panel.input[0]=0; panel.selected=false; }
        int n=(int)strlen(panel.input);
        if (n<panel.capacity-1) { panel.input[n]=*c; panel.input[n+1]=0; }
    }
}

static void show_problem(void) {
    int bad;
    if (!ore_problem(&panel.book,&bad)) return;
    panel.slot=bad;
    oreSpell_t s=ore_resolve(&panel.book,bad);
    panel.part=ORE_EFFECTS;
    panel.row=0;
    orePlan_t plan;
    panel.wiring=ore_plan(&s,graph(),&plan)!=NULL;
    if (panel.wiring) {
        for (int i=0;i<ORE_STEPS;i++)
            if (s.step[i].kind && !incoming(i)) { panel.row=i; break; }
        return;
    }
    if (!*s.name) panel.part=BUTTON;
    else if (!s.range || !s.speed || (s.aim==ORE_SELF && s.delivery!=ORE_INSTANT) ||
             (s.delivery==ORE_HOMING && s.aim!=ORE_UNIT)) panel.part=ORE_CAST;
    else for (int i=0;i<ORE_STEPS;i++) {
        oreStep_t *e=&s.step[i];
        if (e->kind && e->scope==ORE_PRIMARY && s.aim==ORE_POINT && s.delivery!=ORE_LINE) {
            panel.row=i;
            break;
        }
    }
}

static void change_row(int cmd) {
    oreStep_t *list=part(ORE_EFFECTS)->step;
    oreGraph_t *g=graph();
    if (cmd==CLEAR) { set_value((property_t){.value=&step()->kind},0); return; }
    if (cmd==DUPLICATE) {
        for (int i=0;i<ORE_STEPS;i++)
            if (!list[i].kind) {
                list[i]=*step();
                g->prev[i]=g->prev[panel.row];
                panel.row=i;
                return;
            }
        return;
    }
    int dest=panel.row+(cmd==UP ? -1 : 1);
    if (dest<0 || dest>=ORE_STEPS) return;
    /* Renumber both ends of every edge when the guided list changes order. */
    int src=panel.row;
    oreGraph_t old=*g;
    for (int i=0;i<ORE_STEPS;i++) {
        int j=i==src ? dest : i==dest ? src : i;
        g->x[i]=old.x[j];
        g->y[i]=old.y[j];
        int mask=old.prev[j];
        if (((mask>>src)^(mask>>dest))&1) mask^=(1<<src)|(1<<dest);
        g->prev[i]=mask;
    }
    oreStep_t swap=list[dest];
    list[dest]=*step();
    *step()=swap;
    panel.row=dest;
}

static void import_file(const char *path) {
    if (!path || !*path) { strcpy(panel.error,"Copy a file path first."); return; }
    mediaInput_t input={path,panel.role,panel.data};
    if (media_assign(&panel.book,panel.slot,input,panel.error)) close_overlay();
}

static void paste_file(void) {
    char *path=SDL_GetClipboardText();
    if (path) {
        path[strcspn(path,"\r\n")]=0;
        size_t n=strlen(path);
        if (n>=2 && path[0]=='"' && path[n-1]=='"') {
            path[n-1]=0;
            memmove(path,path+1,n-1);
        }
    }
    import_file(path);
    SDL_free(path);
}

/* Commands originate only from the last frame's hit targets or shortcuts. */
static spellResult_t command(int cmd) {
    oreSpell_t *button=panel.book.spell+panel.slot;
    panel.moving=panel.source=-1;
    panel.loop=false;
    if (cmd==WIRING) {
        panel.wiring=!panel.wiring;
        panel.part=ORE_EFFECTS;
    } else if (cmd==ARRANGE) {
        memset(graph()->x,0,sizeof(graph()->x));
        memset(graph()->y,0,sizeof(graph()->y));
    } else if (cmd==RESET_WIRES) {
        graph()->wired=0;
        memset(graph()->prev,0,sizeof(graph()->prev));
    } else if (cmd==ADD_EFFECT) {
        for (int i=0;i<ORE_STEPS;i++) if (!part(ORE_EFFECTS)->step[i].kind) { panel.row=i; break; }
    } else if (cmd>=IMPORT_ICON && cmd<=IMPORT_HIT) {
        panel.role=cmd-IMPORT_ICON;
        panel.error[0]=0;
        panel.modal=IMPORT_ART;
    } else if (cmd==PASTE_PATH) paste_file();
#ifdef _WIN32
    else if (cmd==BROWSE) {
        char path[8192];
        if (media_browse(path,sizeof(path),panel.role!=ORE_ICON)) import_file(path);
    }
#endif
    else if (cmd==USE_STOCK) {
        *asset(panel.role)=(oreMedia_t){0};
        close_overlay();
    } else if (cmd==CANCEL) {
        if (panel.modal==DISCARD || !memcmp(&panel.initial,&panel.book,sizeof(panel.book))) {
            close_overlay();
            return SPELL_DISCARD;
        }
        close_overlay();
        panel.modal=DISCARD;
    } else if (cmd==APPLY || cmd==PLAY || cmd==FIX) {
        if (!ore_validate(&panel.book)) return cmd==PLAY ? SPELL_TEST : SPELL_APPLY;
        show_problem();
    } else if (cmd==CLOSE) close_overlay();
    else if (cmd==BACK || cmd==FORWARD) history(cmd==FORWARD);
    else if (cmd==SHARE) panel.modal=REUSE;
    else if (cmd==LOCAL) ore_copy(&panel.book,panel.slot,panel.slot,panel.part);
    else if (cmd==TEMPLATE) panel.modal=TEMPLATES;
    else if (cmd==BLANK) {
        ore_preset(&panel.book,panel.slot,0);
        strcpy(button->name,"New ability");
        part(ORE_CAST)->delivery=ORE_INSTANT;
        memset(part(ORE_EFFECTS)->step,0,sizeof(button->step));
        panel.row=0;
        panel.wiring=false;
        panel.part=BUTTON;
        close_overlay();
    }
    else if (cmd==NAME) input("Ability name",button->name,sizeof(button->name));
    else if (cmd==TIP) input("Tooltip",node()->tip,sizeof(node()->tip));
    else if (cmd==NEXT) panel.part=next_part[panel.part];
    else if (cmd>=CLEAR && cmd<=DUPLICATE) change_row(cmd);
    else if (cmd>=FIELD_CMD) select_property(cmd);
    else if (cmd>=PICK) {
        if (panel.modal==INPUT) enter_value();
        else { set_value(panel.edit,cmd-PICK); close_overlay(); }
    } else if (cmd>=LINK) {
        ore_link(&panel.book,panel.slot,cmd-LINK,panel.part);
        close_overlay();
    } else if (cmd>=COPY) {
        ore_copy(&panel.book,panel.slot,cmd-COPY,panel.part);
        close_overlay();
    } else if (cmd>=PRESET) {
        ore_preset(&panel.book,panel.slot,cmd-PRESET);
        panel.wiring=false;
        panel.part=BUTTON;
        panel.row=0;
        close_overlay();
    } else if (cmd>=ICON) {
        button->art=cmd-ICON;
        *asset(ORE_ICON)=(oreMedia_t){0};
    }
    else if (cmd>=ROW) { panel.part=ORE_EFFECTS; panel.row=cmd-ROW; }
    else if (cmd>=NODE) panel.part=cmd-NODE;
    else if (cmd>=SLOT) { panel.slot=cmd-SLOT; panel.row=0; }
    return SPELL_EDITING;
}

static int shortcut(SDL_Keysym key) {
    SDL_Keycode k=key.sym;
    bool ctrl=key.mod&(KMOD_CTRL|KMOD_GUI);
    if (k==SDLK_ESCAPE) return panel.modal || panel.moving>=0 || panel.source>=0 ? CLOSE : CANCEL;
    if (panel.modal==IMPORT_ART && ctrl && k==SDLK_v) return PASTE_PATH;
    if (panel.modal==INPUT) {
        if (k==SDLK_RETURN || k==SDLK_KP_ENTER) return PICK;
        if (ctrl && k==SDLK_a) panel.selected=true;
        if (k==SDLK_BACKSPACE || k==SDLK_DELETE) {
            if (panel.selected) panel.input[0]=0;
            else if (panel.input[0]) panel.input[strlen(panel.input)-1]=0;
            panel.selected=false;
        }
        return 0;
    }
    if (panel.modal) return 0;
    if (ctrl && k==SDLK_z) return key.mod&KMOD_SHIFT ? FORWARD : BACK;
    if (ctrl && k==SDLK_y) return FORWARD;
    if (k==SDLK_F5) return PLAY;
    if (!ctrl && k>=SDLK_a && k<=SDLK_z) {
        const char *keys_order="qwer", *index=strchr(keys_order,k);
        if (index) return SLOT+(index-keys_order);
    }
    return 0;
}

spellResult_t spells_event(const SDL_Event *event) {
    int cmd=0;
    if (event->type==SDL_MOUSEMOTION) {
        panel.hover_x=event->motion.x;
        panel.hover_y=event->motion.y;
    }
    /* A direct drop on Button is unambiguous. A model needs an explicit
     * projectile or impact destination before it can change the draft. */
    if (event->type==SDL_DROPFILE && !panel.modal && !panel.wiring && panel.part==BUTTON) {
        panel.role=ORE_ICON;
        panel.modal=IMPORT_ART;
    }
    if (event->type==SDL_DROPFILE && panel.modal==IMPORT_ART) {
        oreBook_t before=panel.book;
        import_file(event->drop.file);
        remember(&before);
        panel.count=0;
        return SPELL_EDITING;
    }
    if (panel.wiring && !panel.modal && (event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP)) {
        oreBook_t before=panel.book;
        if (wiring_event(&event->button)) {
            remember(&before);
            panel.count=0;
            return SPELL_EDITING;
        }
    }
    if (event->type==SDL_QUIT) return command(CANCEL);
    if (event->type==SDL_TEXTINPUT && panel.modal==INPUT) text_input(event->text.text);
    if (event->type==SDL_KEYDOWN && (!event->key.repeat || panel.modal==INPUT)) cmd=shortcut(event->key.keysym);
    if (event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT) {
        SDL_Point point={event->button.x,event->button.y};
        /* Effect rows sit on the parent block. The topmost control wins. */
        for (int i=panel.count-1;i>=0;i--)
            if (SDL_PointInRect(&point,&panel.hit[i].rect)) { cmd=panel.hit[i].cmd; break; }
    }
    if (!cmd) return SPELL_EDITING;
    oreBook_t before=panel.book;
    spellResult_t result=command(cmd);
    if (cmd!=BACK && cmd!=FORWARD) remember(&before);
    panel.count=0;
    return result;
}
