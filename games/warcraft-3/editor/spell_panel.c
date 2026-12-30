/* The diagram and inspector edit the same draft. Only Apply or Test commits
 * the complete graph to the map document as one undoable operation. */
#include "spell_panel.h"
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
       PRESET=60, COPY=70, LINK=80, PICK=90, FIELD_CMD=110 };
enum { NORMAL, TEMPLATES, REUSE, OPTIONS, INPUT, DISCARD };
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

void spells_open(const oreBook_t *book) {
    memset(&panel,0,sizeof(panel));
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
    spell_icon((SDL_Rect){61,246,46,46},s->art);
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
    label(374,629,BOLD,LIGHT,s->delivery==ORE_INSTANT ? "No projectile" : missiles[look.missile]);
    snprintf(buf,sizeof(buf),"Impact    /    %s",impacts[look.impact]);
    label(374,662,BODY,DIM,buf);
    label(44,732,BODY,DIM,"Effects start at impact. Ties run from top to bottom.");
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
    NUMBER(y,"Delay",&e->delay,0,255,-1);
    NUMBER(y+43,"Pulses",&e->repeat,1,10,1);
    if (e->repeat>1) NUMBER(y+86,"Interval",&e->interval,1,255,-1);
    if (y==469) {
        char info[96];
        if (e->repeat>1) {
            double last=(e->delay+(e->repeat-1)*e->interval)/10.0;
            snprintf(info,sizeof(info),"First pulse at %.1f s. Last pulse at %.1f s.",e->delay/10.0,last);
        } else if (e->delay) snprintf(info,sizeof(info),"Starts %.1f seconds after impact.",e->delay/10.0);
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
        label(705,419,BOLD,DIM,"Command icon");
        for (int i=0;i<4;i++) {
            int x=705+i*110;
            control(ICON+i,(SDL_Rect){x,453,99,84},"",i==s->art);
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
        label(705,446,BOLD,MINT,"When the spell lands");
        label(705,485,BODY,DIM,"The impact plays at the hit location or on each");
        label(705,513,BODY,DIM,"unit reached by a chain. Test with F5.");
        label(705,562,BODY,DIM,"Change the command icon under Button.");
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
    if (panel.part==ORE_VISUAL)
        snprintf(buf,100,"%s   /   %s",missiles[v.missile],impacts[v.impact]);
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
    if (panel.modal==DISCARD) {
        label(705,165,TITLE,WARN,"Discard changes?");
        label(705,236,BODY,DIM,"Your changes have not been applied to the map.");
        control(CANCEL,(SDL_Rect){705,293,430,45},"Discard draft",false);
    } else if (panel.modal==OPTIONS) {
        label(705,165,TITLE,LIGHT,panel.edit.title);
        for (int i=panel.edit.low;i<=panel.edit.high;i++)
            control(PICK+i,(SDL_Rect){705,227+i*56,432,45},panel.edit.list[i],i==*panel.edit.value);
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
            spell_icon((SDL_Rect){705,y,36,36},source->art);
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
        spell_icon((SDL_Rect){x+7,77,44,44},item->art);
        label(x+64,89,BOLD,i==panel.slot ? GOLD : DIM,keys[i]);
        clipped((SDL_Rect){x+93,79,178,40},BOLD,item->bind ? LIGHT : DIM,item->bind ? item->name : "Disabled");
    }
    draw_graph(&s);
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
    if (cmd==CLEAR) { *step()=(oreStep_t){0}; return; }
    if (cmd==DUPLICATE) {
        for (int i=0;i<ORE_STEPS;i++)
            if (!list[i].kind) {
                list[i]=*step();
                panel.row=i;
                return;
            }
        return;
    }
    int dest=panel.row+(cmd==UP ? -1 : 1);
    if (dest<0 || dest>=ORE_STEPS) return;
    oreStep_t swap=list[dest];
    list[dest]=*step();
    *step()=swap;
    panel.row=dest;
}

/* Commands originate only from the last frame's hit targets or shortcuts. */
static spellResult_t command(int cmd) {
    oreSpell_t *button=panel.book.spell+panel.slot;
    if (cmd==CANCEL) {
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
        panel.part=BUTTON;
        panel.row=0;
        close_overlay();
    } else if (cmd>=ICON) button->art=cmd-ICON;
    else if (cmd>=ROW) { panel.part=ORE_EFFECTS; panel.row=cmd-ROW; }
    else if (cmd>=NODE) panel.part=cmd-NODE;
    else if (cmd>=SLOT) { panel.slot=cmd-SLOT; panel.row=0; }
    return SPELL_EDITING;
}

static int shortcut(SDL_Keysym key) {
    SDL_Keycode k=key.sym;
    bool ctrl=key.mod&(KMOD_CTRL|KMOD_GUI);
    if (k==SDLK_ESCAPE) return panel.modal ? CLOSE : CANCEL;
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
