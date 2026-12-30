#include "spell_panel.h"
#include <stdio.h>
#include <string.h>

enum { BASE=0x10171c, CARD=0x19242b, FIELD=0x23323c, EDGE=0x3b505b,
       LIGHT=0xf2f4ee, DIM=0xa7bbbe, ACCENT=0xeec270, MINT=0x9cd8c5, WARN=0xff8875 };
enum { APPLY=1, CANCEL, RENAME, PRESET, CLEAR, MOVE_UP, MOVE_DOWN, SLOT=10, ROW=20, CHANGE=30 };
typedef struct { SDL_Rect rect; int command; } hit_t;
typedef struct { uint8_t *value; int low, high; } property_t;
static struct {
    oreBook_t book;
    int slot, row, hover_x, hover_y, count, prop_count;
    hit_t hit[80];
    property_t prop[24];
    bool rename, select_all;
    char error[120];
} panel;
static const char *binds[]={"Disabled","Heroes","Ranged units","Melee units","Workers","Mana users"};
static const char *aims[]={"Unit","Point","Self"};
static const char *relations[]={"Enemies","Allies","Any side"};
static const char *delivery[]={"Instant","Homing","Ballistic","Intercept"};
static const char *arts[]={"Fire bolt","Flame burst","Healing wave","Lightning"};
static const char *layers[]={"Ground + air","Ground","Air"};
static const char *actions[]={"Empty","Damage","Heal","Stun","Burn mana","Restore mana"};
static const char *scopes[]={"Primary","Caster","Area","Chain"};
static const char *conditions[]={"Always","Injured","HP below 50%","Full HP","Has mana",
                                 "Missing mana","Stunned","Hero","Non-hero"};
static const char *keys[]={"Q","W","E","R"};

void spells_open(const oreBook_t *book) {
    memset(&panel,0,sizeof(panel));
    panel.book=*book;
    if (!ore_present(book)) for (int i=0;i<ORE_SLOTS;i++) ore_preset(&panel.book,i,i);
    SDL_StopTextInput();
}

const oreBook_t *spells_draft(void) { return &panel.book; }

static void control(int command, SDL_Rect r, const char *name, bool selected) {
    bool hover=SDL_PointInRect(&(SDL_Point){panel.hover_x,panel.hover_y},&r);
    panel.hit[panel.count++]=(hit_t){r,command};
    fill(r,command==APPLY ? ACCENT : selected ? 0x403928 : hover ? 0x304854 : FIELD);
    outline(r,selected || command==APPLY ? ACCENT : hover ? DIM : EDGE);
    label(r.x+10,r.y+(r.h-20)/2,BOLD,command==APPLY ? BASE : selected ? ACCENT : LIGHT,name);
}

static void field(int x, int y, int width, const char *name, uint8_t *value,
                  const char **list, int low, int high, int unit) {
    int i=panel.prop_count++;
    panel.prop[i]=(property_t){value,low,high};
    char text[48];
    if (list) snprintf(text,sizeof(text),"%s",list[*value]);
    else if (unit<0) snprintf(text,sizeof(text),"%.1f s",*value/10.0);
    else snprintf(text,sizeof(text),"%d",*value*unit);
    label(x,y+8,BODY,DIM,name);
    int start=x+width-208;
    fill((SDL_Rect){start,y,208,36},BASE);
    control(CHANGE+i*2,(SDL_Rect){start,y,32,36},"-",false);
    label(start+43,y+8,BOLD,LIGHT,text);
    control(CHANGE+i*2+1,(SDL_Rect){start+176,y,32,36},"+",false);
}

static void describe(const oreStep_t *e, char *out, size_t size) {
    char unit[24];
    if (e->kind==ORE_STUN) snprintf(unit,sizeof(unit),"%.1f s",e->power/10.0);
    else snprintf(unit,sizeof(unit),"%d",e->power);
    snprintf(out,size,"%s  %s     /     %s     /     %s",actions[e->kind],unit,scopes[e->scope],relations[e->relation]);
}

void spells_draw(SDL_Renderer *renderer) {
    oreSpell_t *s=&panel.book.spell[panel.slot];
    oreStep_t *e=&s->step[panel.row];
    char buf[160];
    panel.count=panel.prop_count=0;
    fill((SDL_Rect){0,0,1184,844},BASE);
    label(24,17,TITLE,ACCENT,"Spell Editor");
    label(202,23,BODY,DIM,"Map abilities");
    control(PRESET,(SDL_Rect){682,12,135,38},"Reset preset",false);
    control(CANCEL,(SDL_Rect){827,12,126,38},"Cancel   Esc",false);
    control(APPLY,(SDL_Rect){963,12,197,38},"Apply to map",false);
    for (int i=0;i<ORE_SLOTS;i++) {
        oreSpell_t *item=&panel.book.spell[i];
        int x=24+286*i;
        control(SLOT+i,(SDL_Rect){x,69,278,59},"",i==panel.slot);
        spell_icon((SDL_Rect){x+7,76,45,45},item->art);
        label(x+65,88,BOLD,i==panel.slot?ACCENT:DIM,keys[i]);
        SDL_RenderSetClipRect(renderer,&(SDL_Rect){x+89,73,182,49});
        label(x+90,88,BOLD,item->bind ? LIGHT:DIM,item->bind ? item->name:"Disabled");
        SDL_RenderSetClipRect(renderer,NULL);
    }
    fill((SDL_Rect){24,147,374,624},CARD);
    fill((SDL_Rect){414,147,746,624},CARD);
    label(42,163,TITLE,LIGHT,"Cast settings");
    control(RENAME,(SDL_Rect){42,205,338,40},"",panel.rename);
    SDL_RenderSetClipRect(renderer,&(SDL_Rect){48,208,267,35});
    int end=label(53,215,BOLD,panel.select_all ? MINT : LIGHT,s->name);
    if (panel.rename) label(end+1,215,BOLD,ACCENT,"|");
    SDL_RenderSetClipRect(renderer,NULL);
    label(319,215,BODY,ACCENT,panel.rename ? "Done":"Edit");
    int y=259;
    field(42,y,338,"Grant to",&s->bind,binds,0,5,0);
    field(42,y+45,338,"Cast on",&s->aim,aims,0,2,0);
    field(42,y+90,338,"Target side",&s->relation,relations,0,2,0);
    field(42,y+135,338,"Unit layer",&s->layer,layers,0,2,0);
    field(42,y+180,338,"Delivery",&s->delivery,delivery,0,3,0);
    field(42,y+225,338,"Mana cost",&s->cost,NULL,0,255,1);
    field(42,y+270,338,"Cooldown",&s->cooldown,NULL,0,255,-1);
    field(42,y+315,338,"Range",&s->range,NULL,1,60,50);
    field(42,y+360,338,"Speed",&s->speed,NULL,1,60,100);
    field(42,y+405,338,"Arc height",&s->arc,NULL,0,40,25);
    field(42,y+450,338,"Visuals",&s->art,arts,0,3,0);

    label(437,163,TITLE,LIGHT,"Effects");
    label(561,170,BODY,DIM,"Select a row to edit");
    control(MOVE_UP,(SDL_Rect){890,160,70,34},"Up",false);
    control(MOVE_DOWN,(SDL_Rect){970,160,78,34},"Down",false);
    control(CLEAR,(SDL_Rect){1058,160,80,34},"Clear",false);
    for (int i=0;i<ORE_STEPS;i++) {
        int top=205+i*49;
        const oreStep_t *row=&s->step[i];
        control(ROW+i,(SDL_Rect){436,top,702,43},"",i==panel.row);
        snprintf(buf,sizeof(buf),"%02d",i+1);
        label(450,top+11,BOLD,i==panel.row?ACCENT:DIM,buf);
        if (!row->kind) { label(493,top+11,BODY,DIM,"Add effect"); continue; }
        describe(row,buf,sizeof(buf));
        label(493,top+11,BOLD,LIGHT,buf);
        if (row->repeat>1) snprintf(buf,sizeof(buf),"%.1f s delay    %dx at %.1f s",row->delay/10.0,row->repeat,row->interval/10.0);
        else snprintf(buf,sizeof(buf),"%.1f s delay    once",row->delay/10.0);
        label(913,top+11,BODY,MINT,buf);
    }
    snprintf(buf,sizeof(buf),"Effect %d",panel.row+1);
    label(437,467,TITLE,LIGHT,buf);
    field(437,511,338,"Action",&e->kind,actions,0,5,0);
    if (e->kind) {
        field(437,555,338,"Apply to",&e->scope,scopes,0,3,0);
        field(437,599,338,"Affects",&e->relation,relations,0,2,0);
        field(437,643,338,e->kind==ORE_STUN?"Duration":"Strength",&e->power,NULL,1,255,e->kind==ORE_STUN?-1:1);
        field(437,687,338,"Delay",&e->delay,NULL,0,255,-1);
        field(801,687,337,"Only if",&e->condition,conditions,0,8,0);
        field(801,511,337,"Pulses",&e->repeat,NULL,1,10,1);
        if (e->repeat>1) field(801,555,337,"Interval",&e->interval,NULL,1,255,-1);
        if (e->scope>=ORE_RADIUS) {
            field(801,599,337,"Radius",&e->radius,NULL,1,60,25);
            field(801,643,337,"Target cap",&e->limit,NULL,1,24,1);
        }
    }
    label(437,737,BODY,DIM,"Delays start at impact. Simultaneous effects run from top to bottom.");
    const char *issue=ore_validate(&panel.book);
    label(25,791,BOLD,issue ? WARN:MINT,issue ? issue :
        "Apply saves the draft to this map. Press F5 in the map view to test it.");
    label(854,791,BODY,DIM,"Shift + click changes numbers by 10");
}

static void adjust_property(int cmd, bool fast) {
    int index=(cmd-CHANGE)/2;
    if (index<0 || index>=panel.prop_count) return;
    property_t *p=panel.prop+index;
    uint8_t *v=p->value;
    int step=fast && p->high>10 ? 10:1;
    int next=*v+(cmd%2 ? step : -step);
    if (p->high<=5 && next>p->high) next=p->low;
    if (p->high<=5 && next<p->low) next=p->high;
    *v=SDL_clamp(next,p->low,p->high);
    oreSpell_t *s=&panel.book.spell[panel.slot];
    oreStep_t *e=&s->step[panel.row];
    if (v==&e->kind && e->kind && !e->power) {
        *e=(oreStep_t){e->kind,s->aim==ORE_POINT ? ORE_RADIUS : ORE_PRIMARY,
                       s->relation,10,8,0,1,5,6,ORE_ALWAYS};
    }
    if (v==&e->repeat && !e->interval) e->interval=5;
    if (v==&e->scope && e->scope>=ORE_RADIUS && !e->radius) e->radius=8;
}

spellResult_t spells_event(const SDL_Event *event) {
    oreSpell_t *s=&panel.book.spell[panel.slot];
    if (event->type==SDL_MOUSEMOTION) {
        panel.hover_x=event->motion.x;
        panel.hover_y=event->motion.y;
    }
    if (event->type==SDL_TEXTINPUT && panel.rename) {
        for (const char *p=event->text.text;*p;p++) {
            if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_",*p)) continue;
            if (panel.select_all) { s->name[0]=0; panel.select_all=false; }
            size_t n=strlen(s->name);
            if (n<sizeof(s->name)-1) { s->name[n]=*p; s->name[n+1]=0; }
        }
    }
    if (event->type==SDL_KEYDOWN) {
        SDL_Keycode k=event->key.keysym.sym;
        if (k==SDLK_ESCAPE) return SPELL_DISCARD;
        if (panel.rename && k==SDLK_BACKSPACE) {
            if (panel.select_all) s->name[0]=0;
            else if (*s->name) s->name[strlen(s->name)-1]=0;
            panel.select_all=false;
        }
        if (k==SDLK_RETURN) { panel.rename=panel.select_all=false; SDL_StopTextInput(); }
    }
    if (event->type!=SDL_MOUSEBUTTONDOWN || event->button.button!=SDL_BUTTON_LEFT) return SPELL_EDITING;
    SDL_Point point={event->button.x,event->button.y};
    int cmd=0;
    for (int i=0;i<panel.count;i++)
        if (SDL_PointInRect(&point,&panel.hit[i].rect)) { cmd=panel.hit[i].command; break; }
    panel.rename=panel.select_all=(cmd==RENAME && !panel.rename);
    if (panel.rename) SDL_StartTextInput(); else SDL_StopTextInput();
    if (cmd==APPLY && !ore_validate(&panel.book)) return SPELL_APPLY;
    if (cmd==CANCEL) return SPELL_DISCARD;
    if (cmd==PRESET) ore_preset(&panel.book,panel.slot,panel.slot);
    if (cmd==CLEAR) memset(s->step+panel.row,0,sizeof(oreStep_t));
    if (cmd==MOVE_UP || cmd==MOVE_DOWN) {
        int target=panel.row+(cmd==MOVE_UP?-1:1);
        if (target>=0 && target<ORE_STEPS) {
            oreStep_t temp=s->step[panel.row];
            s->step[panel.row]=s->step[target];
            s->step[target]=temp;
            panel.row=target;
        }
    }
    if (cmd>=CHANGE) adjust_property(cmd,(SDL_GetModState()&KMOD_SHIFT)!=0);
    else if (cmd>=ROW) panel.row=cmd-ROW;
    else if (cmd>=SLOT) { panel.slot=cmd-SLOT; panel.row=0; }
    return SPELL_EDITING;
}
