/* Project index view. Selection and filters are local to the browser, never part of map undo. */
#include "desktop.h"
#include "browser.h"
#include "project.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

enum { BG=0x10171c, SURFACE=0x19242b, DIVIDER=0x32444e, ACTIVE=0x223f4a,
       ACCENT=0xeec270, WHITE=0xebf2f1, SOFT=0xa7bbbe, CYAN=0x83d8da, WARN=0xff9386 };
enum { ROWS=12, STEP=42, FIRST=225 };
static const SDL_Rect back={967,24,185,42}, reload={802,24,151,42}, copy={973,750,163,44};
static const SDL_Rect prev={964,101,84,40}, next={1058,101,94,40};
static char filter[65], note[256];
static size_t page, matches, selected, rows[ROWS];
static int group;
static bool failed;

static void refresh(void) {
    failed=!project_refresh();
    snprintf(note,sizeof(note),"%s",failed ? project_error : "Registry refreshed");
    page=selected=0;
}

void browser_open(void) {
    group=-1;
    filter[0]=0;
    refresh();
    SDL_StartTextInput();
}

static bool contains(const char *text) {
    if (!*filter) return true;
    size_t n=strlen(filter);
    for (;*text;text++)
        if (!strncasecmp(text,filter,n)) return true;
    return false;
}

static void control(SDL_Rect rect, const char *text, bool enabled) {
    fill(rect,enabled ? ACTIVE:SURFACE);
    outline(rect,enabled ? CYAN:DIVIDER);
    label(rect.x+15,rect.y+10,BOLD,enabled ? WHITE:SOFT,text);
}

static SDL_Rect tab(int i) { return (SDL_Rect){32,181+(i+1)*54,216,46}; }

/* Only retain indices for the visible page. Never keep pointers across a rescan. */
static void select_page(void) {
    matches=0;
    for (size_t i=0;i<project.count;i++) {
        projectItem_t *item=project.items+i;
        if ((group>=0 && group!=item->group) || !contains(item->path)) continue;
        if (matches>=page && matches<page+ROWS) rows[matches-page]=i;
        matches++;
    }
    if (selected>=matches) selected=page;
}

void browser_draw(SDL_Renderer *r) {
    char text[320];
    select_page();
    fill((SDL_Rect){0,0,1184,844},BG);
    fill((SDL_Rect){0,0,1184,86},SURFACE);
    label(32,26,TITLE,ACCENT,PROJECT_TITLE);
    label(215,31,BOLD,SOFT,"/    Project files");
    control(reload,"Refresh   F5",true);
    control(back,"Back to map   Esc",true);
    fill((SDL_Rect){32,101,684,40},SURFACE);
    label(46,111,BODY,*filter ? WHITE:SOFT,*filter ? filter:"Type to filter by file name or path");
    snprintf(text,sizeof(text),"%zu - %zu  /  %zu",matches ? page+1:0,SDL_min(page+ROWS,matches),matches);
    label(755,111,BOLD,SOFT,text);
    control(prev,"Prev",page>0);
    control(next,"Next",page+ROWS<matches);
    for (int i=-1;i<PR_COUNT;i++) {
        SDL_Rect box=tab(i);
        fill(box,group==i ? ACTIVE:SURFACE);
        if (group==i) fill((SDL_Rect){box.x,box.y,4,box.h},CYAN);
        label(49,box.y+12,BOLD,WHITE,i<0 ? "All files":project_dirs[i]);
        snprintf(text,sizeof(text),"%zu",i<0 ? project.count:project.totals[i]);
        label(177,box.y+12,BODY,CYAN,text);
    }
    label(32,494,BOLD,ACCENT,"Startup map");
    label(32,531,BODY,WHITE,project.entry);
    label(32,620,BOLD,ACCENT,"Working files");
    label(32,658,BODY,SOFT,"Keep originals in Source.");
    label(32,686,BODY,SOFT,"Only exports belong");
    label(32,714,BODY,SOFT,"in the registry.");
    fill((SDL_Rect){272,181,880,42},SURFACE);
    label(289,191,BOLD,SOFT,"Project path");
    label(988,191,BOLD,SOFT,"Bytes");
    if (!matches) label(289,250,BODY,SOFT,"No files here yet. Add exports to the project folder and refresh.");
    for (size_t i=0;i<ROWS && page+i<matches;i++) {
        const projectItem_t *item=project.items+rows[i];
        int y=FIRST+(int)i*STEP;
        if (selected==page+i) fill((SDL_Rect){272,y,880,STEP-1},ACTIVE);
        fill((SDL_Rect){272,y+STEP-1,880,1},DIVIDER);
        SDL_RenderSetClipRect(r,&(SDL_Rect){282,y,678,STEP});
        label(289,y+10,BODY,selected==page+i ? CYAN:WHITE,item->path);
        SDL_RenderSetClipRect(r,NULL);
        snprintf(text,sizeof(text),"%lld",item->bytes);
        label(988,y+10,BODY,SOFT,text);
    }
    control(copy,"Copy path",matches>0);
    SDL_RenderSetClipRect(r,&(SDL_Rect){272,740,675,95});
    label(273,751,BOLD,failed ? WARN:CYAN,note);
    label(273,789,BODY,SOFT,project.root);
    SDL_RenderSetClipRect(r,NULL);
}

static void copy_path(void) {
    if (selected>=matches || selected<page || selected-page>=ROWS) return;
    failed=SDL_SetClipboardText(project.items[rows[selected-page]].path)!=0;
    snprintf(note,sizeof(note),"%s",failed ? "Could not copy path":"Project path copied");
}

static void step(int delta) {
    if (delta<0 && page>=ROWS) page-=ROWS;
    if (delta>0 && page+ROWS<matches) page+=ROWS;
    selected=page;
}

/* Return true to close. F5 rescans while browsing, so it cannot start a match behind this view. */
bool browser_event(const SDL_Event *e) {
    if (e->type==SDL_DROPFILE) SDL_free(e->drop.file);
    if (e->type==SDL_QUIT) return true;
    if (e->type==SDL_MOUSEWHEEL) step(-e->wheel.y);
    if (e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT) {
        SDL_Point m={e->button.x,e->button.y};
        if (SDL_PointInRect(&m,&back)) return true;
        if (SDL_PointInRect(&m,&reload)) refresh();
        if (SDL_PointInRect(&m,&prev)) step(-1);
        if (SDL_PointInRect(&m,&next)) step(1);
        if (SDL_PointInRect(&m,&copy)) copy_path();
        for (int i=-1;i<PR_COUNT;i++) {
            SDL_Rect box=tab(i);
            if (SDL_PointInRect(&m,&box)) { group=i; selected=page=0; }
        }
        if (m.x>=272 && m.x<1152 && m.y>=FIRST && m.y<FIRST+ROWS*STEP) {
            size_t hit=page+(m.y-FIRST)/STEP;
            if (hit<matches) selected=hit;
        }
    }
    if (e->type==SDL_TEXTINPUT && strlen(filter)+strlen(e->text.text)<sizeof(filter)) {
        strcat(filter,e->text.text);
        page=selected=0;
    }
    if (e->type==SDL_KEYDOWN) {
        SDL_Keycode key=e->key.keysym.sym;
        if (key==SDLK_ESCAPE || key==SDLK_F2) return true;
        if (key==SDLK_F5) refresh();
        if (key==SDLK_BACKSPACE && *filter) { filter[strlen(filter)-1]=0; page=selected=0; }
        if (key==SDLK_PAGEUP) step(-1);
        if (key==SDLK_PAGEDOWN) step(1);
        if (key==SDLK_DOWN && selected+1<matches) selected++;
        if (key==SDLK_UP && selected) selected--;
        page=selected/ROWS*ROWS;
        if (key==SDLK_RETURN) copy_path();
    }
    return false;
}
