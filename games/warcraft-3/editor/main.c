#include "desktop.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { WIDTH = 1184, HEIGHT = 844, LEFT = 24, TOP = 80, CANVAS = 720 };
enum { INK = 0x10171c, PANEL = 0x19242b, LINE = 0x364750, TEXT = 0xe8eee9,
       MUTED = 0xa7bbbe, GOLD = 0xeec270, RED = 0xef655c, BLUE = 0x609cf7 };
enum { NONE, NEW, OPEN, SAVE, SAVE_AS, TEST, UNDO, REDO, GRID, P1, P2, RACE,
       SMALL, MEDIUM, LARGE, ROC, TFT, ACCEPT, CANCEL, QUIT, RESET_VIEW, TOOL = 40, FILE_ROW = 80 };
typedef struct { SDL_Rect rect; int action; } button_t;
static const char *races[] = {"Human", "Orc", "Undead", "Night Elf"};
static const char *tools[] = {"Grass", "Dirt", "Path", "Rough", "Rock", "Water",
                              "Start", "Mine", "Trees", "Worker", "Melee", "Ranged", "Barracks", "Erase"};
static const char *troops[][4] = {
    {"Peasant","Footman","Rifleman","Barracks"}, {"Peon","Grunt","Headhunter","Barracks"},
    {"Acolyte","Ghoul","Crypt Fiend","Crypt"}, {"Wisp","Archer","Huntress","Ancient of War"}
};

static document_t doc;
static map_t saved;
static char name[NAME_SIZE], entry[NAME_SIZE], status[ERROR_SIZE], files[6][NAME_SIZE];
static const char *data, *base;
static SDL_Renderer *renderer;
static button_t buttons[64];
static int button_count, modal, mx, my, drag, last = -1, brush = BRUSH_PATH, diameter = 1;
static int zoom = 15, pan_x, pan_y;
static bool exists, grid, edition, quit, alert, discard;
static const SDL_Rect canvas = {LEFT, TOP, CANVAS, CANVAS};

static bool dirty(void) { return !exists || memcmp(&saved, &doc.map, sizeof(saved)); }
static const char *ext(bool tft) { return tft ? "w3x" : "w3m"; }
static int clamp(int n, int high) { return n < 0 ? 0 : n > high ? high : n; }

static void message(const char *text, bool error) {
    snprintf(status, sizeof(status), "%s", text);
    alert = error;
}

static bool save(const char *to, bool replace) {
    if (!save_map(data, to, &doc.map, replace ? &saved : NULL, status)) {
        alert = true;
        return false;
    }
    if (to != name) strcpy(name, to);
    saved = doc.map;
    exists = true;
    alert = false;
    snprintf(status, sizeof(status), "Saved Maps/Editor/%s.%s", name, ext(doc.map.tft));
    return true;
}

static bool available(const char *file) {
    char path[1200];
    struct stat st;
    snprintf(path, sizeof(path), "%s/%s", data, file);
    return !stat(path, &st);
}

static bool run(bool smoke) {
    map_t current;
    if ((dirty() && !save(name, exists)) || !load_map(data, name, doc.map.tft, &current, status)) {
        alert = true;
        return false;
    }
    if (memcmp(&doc.map, &current, sizeof(current))) {
        message("File changed. Reopen the map or use Save As.", true);
        return false;
    }
    if (!available("War3.mpq") || (doc.map.tft && !available("War3x.mpq"))) {
        message("Test Map needs your extracted game archives. Check -data.", true);
        return false;
    }
    if (!launch_game(base, data, name, doc.map.tft, smoke, status)) {
        alert = true;
        return false;
    }
    message("Test match running. You can keep editing.", false);
    return true;
}

static void list_files(void) {
    char dir[1200];
    snprintf(dir, sizeof(dir), "%s/Maps/Editor", data);
    memset(files, 0, sizeof(files));
    DIR *folder = opendir(dir);
    if (!folder) return;
    struct dirent *item;
    int i = 0;
    while (i < 6 && (item = readdir(folder))) {
        const char *dot = strrchr(item->d_name, '.');
        if (!dot || strcmp(dot+1, ext(edition)) || dot-item->d_name >= NAME_SIZE) continue;
        memset(files[i], 0, NAME_SIZE);
        memcpy(files[i], item->d_name, dot-item->d_name);
        if (valid_name(files[i])) i++;
        else files[i][0] = 0;
    }
    closedir(folder);
}

static void dialog(int action) {
    modal = action;
    entry[0] = 0;
    edition = doc.map.tft;
    discard = false;
    message("", false);
    if (action == OPEN) list_files();
    if (action != NONE && action != QUIT) SDL_StartTextInput();
    else SDL_StopTextInput();
}

static void reset_view(void) {
    zoom = 15;
    pan_x = pan_y = 0;
}

static void accept(void) {
    if (modal == QUIT) { quit = true; return; }
    if (!valid_name(entry)) {
        message("Use 1 to 31 letters, digits, underscores or hyphens.", true);
        return;
    }
    if (modal == SAVE_AS) {
        if (!save(entry, false)) return;
        modal = NONE;
        SDL_StopTextInput();
        return;
    }
    if (dirty() && !discard) {
        discard = true;
        message("Unsaved changes. Confirm again to discard them.", true);
        return;
    }
    if (modal == OPEN) {
        map_t selected;
        if (!load_map(data, entry, edition, &selected, status)) { alert = true; return; }
        memset(&doc, 0, sizeof(doc));
        saved = doc.map = selected;
        exists = true;
    } else {
        new_map(&doc, edition, false);
        exists = false;
    }
    strcpy(name, entry);
    reset_view();
    dialog(NONE);
}

static void action(int id) {
    end_stroke(&doc);
    drag = 0;
    if (id >= FILE_ROW) { strcpy(entry, files[id-FILE_ROW]); discard = false; return; }
    if (id >= TOOL) { brush = id - TOOL; message("", false); return; }
    switch (id) {
        case QUIT: if (dirty()) dialog(QUIT); else quit = true; break;
        case NEW: case OPEN: case SAVE_AS: dialog(id); break;
        case SAVE: save(name, exists); break;
        case TEST: run(false); break;
        case UNDO: if (undo(&doc)) message("Undone.", false); break;
        case REDO: if (redo(&doc)) message("Redone.", false); break;
        case GRID: grid = !grid; break;
        case P1: case P2: doc.player = id-P1; break;
        case RACE: cycle_race(&doc); break;
        case SMALL: case MEDIUM: case LARGE: diameter = 1+2*(id-SMALL); break;
        case ROC: case TFT:
            edition = id == TFT;
            discard = false;
            if (modal == OPEN) list_files();
            break;
        case ACCEPT: accept(); break;
        case CANCEL: dialog(NONE); break;
        case RESET_VIEW: reset_view(); break;
    }
}

static bool inside(SDL_Rect r) {
    return mx >= r.x && my >= r.y && mx < r.x+r.w && my < r.y+r.h;
}

static int cell_at_mouse(void) {
    if (!inside(canvas)) return -1;
    return (SIDE-1-(my-TOP+pan_y)/zoom)*SIDE + (mx-LEFT+pan_x)/zoom;
}

static SDL_Rect cell_rect(int cell) {
    return (SDL_Rect){LEFT+cell%SIDE*zoom-pan_x, TOP+(SIDE-1-cell/SIDE)*zoom-pan_y, zoom, zoom};
}

static int radius(int tool) {
    return tool < BRUSH_START || tool == BRUSH_TREE || tool == BRUSH_ERASE ? diameter/2 : 0;
}

static void stamp(int x, int y, int tool, bool preview) {
    int r = radius(tool);
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx*dx + dy*dy > r*r+r || x+dx < BORDER || x+dx >= SIDE-BORDER ||
                y+dy < BORDER || y+dy >= SIDE-BORDER) continue;
            int c = (y+dy)*SIDE+x+dx;
            if (preview) outline(cell_rect(c), GOLD);
            else paint(&doc, c, tool);
        }
    }
}

static void stroke(void) {
    int c = cell_at_mouse();
    if (c < 0) { last = -1; return; }
    int tool = drag == SDL_BUTTON_RIGHT ? BRUSH_ERASE : brush;
    if (last < 0) last = c;
    int x = last%SIDE, y = last/SIDE;
    int dx = c%SIDE-x, dy = c/SIDE-y;
    int steps = SDL_max(abs(dx), abs(dy));
    if (!steps || (tool >= BRUSH_START && tool != BRUSH_TREE && tool != BRUSH_ERASE))
        stamp(c%SIDE, c/SIDE, tool, false);
    else
        for (int i = 1; i <= steps; i++) stamp(x+dx*i/steps, y+dy*i/steps, tool, false);
    last = c;
}

static void draw_map(void) {
    SDL_RenderSetClipRect(renderer, &canvas);
    for (int layer = 0; layer < 3; layer++) {
        for (int c = 0; c < CELLS; c++) {
            SDL_Rect r = cell_rect(c);
            if (!SDL_HasIntersection(&canvas, &r)) continue;
            int obj = doc.map.object[c], kind = obj%OWNER, player = obj/OWNER;
            int noise = (c*71 + c/SIDE*13) % 43;
            if (!layer) {
                picture(r, doc.map.ground[c], 0, noise);
                if (grid) {
                    SDL_SetRenderDrawColor(renderer, 20, 27, 20, 95);
                    SDL_RenderDrawRect(renderer, &r);
                }
            } else if (layer == 1 && kind == BRUSH_TREE) {
                picture(r, kind, 0, noise);
            } else if (layer == 2 && kind && kind != BRUSH_TREE) {
                int accent = kind == BRUSH_MINE ? GOLD : player ? BLUE : RED;
                int pad = (kind == BRUSH_START || kind == BRUSH_BARRACKS ? zoom :
                           kind == BRUSH_MINE ? zoom*2/3 : zoom/5);
                r.x -= pad; r.y -= pad; r.h = r.w = zoom+pad*2;
                fill((SDL_Rect){r.x-3,r.y-3,r.w+6,r.h+6},INK);
                fill((SDL_Rect){r.x-2,r.y-2,r.w+4,r.h+4},accent);
                picture(r, kind, doc.map.race[player], 0);
                if (kind == BRUSH_START) {
                    fill((SDL_Rect){r.x-2,r.y-2,19,20},accent);
                    label(r.x+3,r.y-3,BOLD,INK,player ? "2" : "1");
                }
            }
        }
    }
    SDL_Rect area = cell_rect((SIDE-1-BORDER)*SIDE+BORDER);
    area.w = area.h = (SIDE-2*BORDER)*zoom;
    SDL_Rect bands[] = {{LEFT,TOP,CANVAS,area.y-TOP},{LEFT,area.y+area.h,CANVAS,TOP+CANVAS-area.y-area.h},
        {LEFT,area.y,area.x-LEFT,area.h},{area.x+area.w,area.y,LEFT+CANVAS-area.x-area.w,area.h}};
    SDL_SetRenderDrawColor(renderer, 5, 14, 18, 164);
    for (int i = 0; i < 4; i++) if (bands[i].w>0 && bands[i].h>0) SDL_RenderFillRect(renderer, &bands[i]);
    outline(area, 0xb69c59);
    int c = cell_at_mouse();
    if (c >= 0 && !modal) stamp(c%SIDE,c/SIDE,drag == SDL_BUTTON_RIGHT ? BRUSH_ERASE : brush,true);
    SDL_RenderSetClipRect(renderer, NULL);
    outline(canvas, LINE);
}

static void button(int id, int x, int y, int w, int h, const char *text, bool active) {
    SDL_Rect r = {x,y,w,h};
    bool hover = inside(r);
    buttons[button_count++] = (button_t){r,id};
    bool gold = id == TEST || id == ACCEPT;
    fill(r, gold ? (hover ? 0xffde94 : GOLD) : active ? 0x3c392b : hover ? 0x34464f : 0x222f37);
    outline(r, gold || active ? GOLD : hover ? MUTED : LINE);
    int offset = 13;
    if (id >= TOOL && id < FILE_ROW) {
        int size = h-12;
        picture((SDL_Rect){x+6,y+6,size,size}, id-TOOL, doc.map.race[doc.player], 0);
        offset = size+14;
    } else if (id == P1 || id == P2) {
        fill((SDL_Rect){x+10,y+10,5,h-20},id == P1 ? RED : BLUE);
        offset = 24;
    }
    label(x+offset,y+(h-20)/2,BOLD,gold ? INK : active ? GOLD : TEXT,text);
}

static void prompt(void) {
    SDL_SetRenderDrawColor(renderer, 5, 10, 15, 193);
    SDL_RenderFillRect(renderer,NULL);
    button_count = 0;
    int x = 312, y = modal == OPEN ? 154 : 244;
    int bottom = y+(modal == OPEN ? 498 : 304);
    SDL_Rect panel = {x,y,560,bottom-y};
    fill(panel,PANEL); outline(panel,LINE);
    label(x+24,y+20,TITLE,TEXT,modal == OPEN ? "Open map" : modal == NEW ? "New map" :
          modal == QUIT ? "Discard unsaved changes?" : "Save map as");
    if (modal != QUIT) {
        label(x+24,y+65,BODY,MUTED,"Map name    /    Maps/Editor");
        fill((SDL_Rect){x+24,y+93,512,41},INK);
        int at = label(x+36,y+103,BOLD,TEXT,entry);
        label(at,y+103,BODY,GOLD,edition ? ".w3x" : ".w3m");
        if (modal != SAVE_AS) {
            button(ROC,x+24,y+144,251,38,"Reign of Chaos",!edition);
            button(TFT,x+285,y+144,251,38,"The Frozen Throne",edition);
        }
        if (modal == OPEN) {
            for (int i = 0; i < 6 && files[i][0]; i++)
                button(FILE_ROW+i,x+24,y+191+i*32,512,30,files[i],!strcmp(entry,files[i]));
            if (!files[0][0]) label(x+24,y+200,BODY,MUTED,"No saved maps for this edition.");
        }
        label(x+24,bottom-96,BODY,alert ? RED : MUTED,*status ? status : "Type a name, then press Enter.");
    }
    button(CANCEL,x+24,bottom-64,158,40,"Cancel   Esc",false);
    button(ACCEPT,x+324,bottom-64,212,40,modal == QUIT ? "Discard and quit" :
           discard ? "Discard and continue" : modal == OPEN ? "Open map" : modal == NEW ? "Create map" : "Save a copy",false);
}

static void draw(void) {
    button_count = 0;
    char buf[128];
    fill((SDL_Rect){0,0,WIDTH,HEIGHT},INK);
    fill((SDL_Rect){0,0,WIDTH,62},PANEL);
    label(24,15,TITLE,GOLD,"World Editor");
    snprintf(buf,sizeof(buf),"%s.%s%s",name,ext(doc.map.tft),dirty() ? " *" : "");
    label(211,20,BOLD,TEXT,buf);
    button(NEW,613,11,76,40,"New",false);
    button(OPEN,697,11,80,40,"Open",false);
    button(SAVE,785,11,76,40,"Save",false);
    button(SAVE_AS,869,11,96,40,"Save As",false);
    button(TEST,979,11,181,40,"Test Map       F5",false);
    draw_map();
    int x = 780;
    fill((SDL_Rect){762,TOP,398,CANVAS},PANEL);
    label(x,98,TITLE,TEXT,"Terrain");
    label(x+156,104,BODY,MUTED,"Size");
    for (int i = 0; i < 3; i++)
        button(SMALL+i,x+207+i*54,94,47,38,i == 0 ? "1" : i == 1 ? "3" : "5",diameter==i*2+1);
    for (int i = 0; i < 6; i++)
        button(TOOL+i,x+i%3*123,148+i/3*56,116,49,tools[i],brush==i);
    label(x,274,TITLE,TEXT,"Objects");
    int scenery[] = {BRUSH_TREE,BRUSH_MINE,BRUSH_ERASE};
    for (int i = 0; i < 3; i++)
        button(TOOL+scenery[i],x+i*123,318,116,49,tools[scenery[i]],brush==scenery[i]);
    label(x,387,TITLE,TEXT,"Players");
    button(P1,x,430,176,42,"1    Player",!doc.player);
    button(P2,x+184,430,178,42,"2    Computer",doc.player);
    int race = doc.map.race[doc.player];
    snprintf(buf,sizeof(buf),"Race      %s",races[race]);
    button(RACE,x,480,362,42,buf,false);
    label(x+276,491,BODY,GOLD,"Change");
    button(TOOL+BRUSH_START,x,530,362,46,"Set starting location",brush==BRUSH_START);
    for (int i = 0; i < 4; i++)
        button(TOOL+BRUSH_WORKER+i,x+i%2*184,584+i/2*53,178,46,troops[race][i],brush==BRUSH_WORKER+i);
    fill((SDL_Rect){x,702,362,1},LINE);
    button(UNDO,x,719,80,37,"Undo",false);
    button(REDO,x+87,719,77,37,"Redo",false);
    button(GRID,x+171,719,71,37,"Grid",grid);
    button(RESET_VIEW,x+249,719,113,37,"Fit map",false);
    label(x,766,BODY,MUTED,doc.map.tft ? "The Frozen Throne" : "Reign of Chaos");
    label(x+254,766,BODY,MUTED,"48 x 48");
    int c = cell_at_mouse();
    if (c >= 0) snprintf(buf,sizeof(buf),"X %02d   Y %02d",c%SIDE,c/SIDE);
    else strcpy(buf,"Overview");
    label(24,811,BOLD,GOLD,buf);
    label(168,811,BODY,alert ? RED : TEXT,*status ? status :
          "Left drag to paint      Right drag to erase objects      Wheel to zoom      Middle drag to pan");
    if (modal) prompt();
}

static void key(SDL_KeyboardEvent e) {
    SDL_Keycode k = e.keysym.sym;
    if (modal) {
        if (k == SDLK_ESCAPE) action(CANCEL);
        else if (k == SDLK_RETURN && !e.repeat) action(ACCEPT);
        else if (k == SDLK_BACKSPACE && *entry) { entry[strlen(entry)-1]=0; discard=false; }
        return;
    }
    if (e.keysym.mod & (KMOD_CTRL|KMOD_GUI)) {
        if (k == SDLK_z) action(e.keysym.mod & KMOD_SHIFT ? REDO : UNDO);
        if (k == SDLK_y) action(REDO);
        if (k == SDLK_s) action(e.keysym.mod & KMOD_SHIFT ? SAVE_AS : SAVE);
        if (k == SDLK_n) action(NEW);
        if (k == SDLK_o) action(OPEN);
    } else if (k == SDLK_F5 && !e.repeat) action(TEST);
    else if (k == SDLK_g) action(GRID);
    else if (k == SDLK_HOME) action(RESET_VIEW);
}

static void event(SDL_Event e) {
    if (e.type == SDL_QUIT) action(QUIT);
    if (e.type == SDL_KEYDOWN) key(e.key);
    if (e.type == SDL_TEXTINPUT && modal && modal != QUIT) {
        size_t n = strlen(entry);
        for (const char *p = e.text.text; *p && n < NAME_SIZE-1; p++) {
            if (!valid_name((char[]){*p,0})) continue;
            entry[n++] = *p;
            entry[n] = 0;
        }
        discard = false;
        message("",false);
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        mx = e.button.x; my = e.button.y;
        if (!modal && inside(canvas)) {
            drag = e.button.button;
            last = -1;
            message("",false);
            if (drag != SDL_BUTTON_MIDDLE) stroke();
        } else if (e.button.button == SDL_BUTTON_LEFT) {
            for (int i = 0; i < button_count; i++)
                if (inside(buttons[i].rect)) { action(buttons[i].action); break; }
        }
    }
    if (e.type == SDL_MOUSEBUTTONUP || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
        end_stroke(&doc);
        drag = 0;
    }
    if (e.type == SDL_MOUSEMOTION) {
        if (drag == SDL_BUTTON_MIDDLE) {
            pan_x = clamp(pan_x+mx-e.motion.x,zoom*SIDE-CANVAS);
            pan_y = clamp(pan_y+my-e.motion.y,zoom*SIDE-CANVAS);
        }
        mx = e.motion.x; my = e.motion.y;
        if (drag && drag != SDL_BUTTON_MIDDLE) stroke();
    }
    if (e.type == SDL_MOUSEWHEEL && !modal && inside(canvas)) {
        int next = 15+clamp(zoom-15+5*e.wheel.y,45);
        pan_x = clamp((pan_x+mx-LEFT)*next/zoom-mx+LEFT,next*SIDE-CANVAS);
        pan_y = clamp((pan_y+my-TOP)*next/zoom-my+TOP,next*SIDE-CANVAS);
        zoom = next;
    }
}

static bool capture(const char *path) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0,WIDTH,HEIGHT,32,SDL_PIXELFORMAT_ARGB8888);
    if (!s) return false;
    bool ok = !SDL_RenderReadPixels(renderer,NULL,s->format->format,s->pixels,s->pitch) &&
              !SDL_SaveBMP(s,path);
    SDL_FreeSurface(s);
    return ok;
}

int main(int argc, char **argv) {
    bool tft = false, smoke = false, example = false;
    const char *output = NULL, *stem = "AlderFord";
    data = "data/Warcraft III";
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-data") && i+1 < argc) data = argv[++i];
        else if (!strcmp(argv[i], "-map") && i+1 < argc) stem = argv[++i];
        else if (!strcmp(argv[i], "-tft")) tft = true;
        else if (!strcmp(argv[i], "-roc")) tft = false;
        else if (!strcmp(argv[i], "--example")) example = true;
        else if (!strcmp(argv[i], "--smoke")) smoke = true;
        else if (!strcmp(argv[i], "--capture") && i+1 < argc) output = argv[++i];
        else {
            fprintf(stderr,"worldeditor -data DIR [-roc|-tft] [-map NAME] [--example|--smoke|--capture FILE.bmp]\n");
            return 2;
        }
    }
    if (!valid_name(stem) || !*data || strlen(data) > 900) return 2;
    strcpy(name,stem);
    base = SDL_GetBasePath();
    if (!base) return 1;
    struct stat st;
    char path[1152];
    snprintf(path,sizeof(path),"%s/Maps/Editor/%s.%s",data,name,ext(tft));
    if (!stat(path,&st)) {
        if (load_map(data,name,tft,&doc.map,status)) {
            exists = true;
            saved = doc.map;
        } else {
            fprintf(stderr,"%s\n",status);
            if (example || smoke || output) return 1;
            new_map(&doc,tft,true);
            message("Existing file is protected. Use Open or Save As.",true);
        }
    } else new_map(&doc,tft,true);
    if (example || smoke) {
        if (smoke ? !run(true) : !exists && !save(name,false)) {
            fprintf(stderr,"%s\n",status);
            return 1;
        }
        if (smoke) {
            int result;
            do { SDL_Delay(50); result = poll_game(); } while (result == 1);
            if (result != 2) return 1;
        }
        puts(path);
        return 0;
    }
    if (!available("War3.mpq")) message("No War3.mpq found. Set -data to the extracted archive folder.",true);
    if (SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr,"%s\n",SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
    SDL_Window *window = SDL_CreateWindow("OpenRealm  /  World Editor",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,WIDTH,HEIGHT,output ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE);
    if (window) renderer = SDL_CreateRenderer(window,-1,output ? SDL_RENDERER_SOFTWARE : 0);
    if (!renderer || SDL_RenderSetLogicalSize(renderer,WIDTH,HEIGHT) || !load_art(renderer,base,data)) {
        fprintf(stderr,"Could not initialize editor window or fonts: %s\n",SDL_GetError());
        return 1;
    }
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    SDL_StopTextInput();
    int result = 0;
    while (!quit) {
        draw();
        if (output) {
            if (!capture(output)) { fprintf(stderr,"%s\n",SDL_GetError()); result = 1; }
            break;
        }
        SDL_RenderPresent(renderer);
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e,100)) event(e);
        int state = poll_game();
        if (state == 2) message("Test match closed.",false);
        if (state < 0) message("Test match failed. Check the game log.",true);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_free((void *)base);
    SDL_Quit();
    return result;
}
