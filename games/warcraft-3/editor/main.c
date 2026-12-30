#include "desktop.h"
#include "spell_panel.h"
#include "media.h"
#ifdef BZ_PROJECT_EDITOR
#include "project.h"
#include "browser.h"
#define EDITOR_TITLE PROJECT_TITLE "  /  World Editor"
#else
#define EDITOR_TITLE "OpenRealm  /  World Editor"
#endif
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <sys/stat.h>

enum { WIDTH = 1184, HEIGHT = 844, LEFT = 24, TOP = 80, CANVAS = 720 };
enum { INK = 0x10171c, PANEL = 0x19242b, LINE = 0x364750, TEXT = 0xe8eee9,
       MUTED = 0xa7bbbe, GOLD = 0xeec270, RED = 0xef655c, BLUE = 0x609cf7 };
enum { NONE, NEW, OPEN, SAVE, SAVE_AS, TEST, UNDO, REDO, GRID, P1, P2, RACE,
       SMALL, MEDIUM, LARGE, ROC, TFT, ACCEPT, CANCEL, QUIT, RESET_VIEW, IMPORT, BACK, NEXT,
       OVERLAY, PREV_TILE, NEXT_TILE, SPELLS, LOW_LOAD, PROJECT, TOOL = 40, TERRAIN_TOOL = 56, FILE_ROW = 80 };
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
static terrain_t *terrain;
static int selected_tile, tile_page, page, selected, matches, catalog_size;
static catalog_item_t catalog[1024];
static int results[1024];
static bool overlay, low_load;
static char dropped[1024];
static char name[NAME_SIZE], entry[NAME_SIZE], status[ERROR_SIZE], files[6][NAME_SIZE];
static const char *data, *base, *maps;
static SDL_Renderer *renderer;
static button_t buttons[64];
static int button_count, modal, mx, my, drag, last = -1, brush = BRUSH_PATH, diameter = 1;
static int zoom = 15, pan_x, pan_y;
static bool exists, grid, edition, quit, alert, discard;
static const SDL_Rect canvas = {LEFT, TOP, CANVAS, CANVAS};

static bool dirty(void) {
    return !exists || (terrain ? terrain_dirty(terrain) : memcmp(&saved,&doc.map,sizeof(saved)));
}
static bool changed(void) {
    return terrain ? terrain_dirty(terrain) : memcmp(&saved,&doc.map,sizeof(saved));
}
static const char *ext(bool tft) { return tft ? "w3x" : "w3m"; }
static int clamp(int n, int high) { return n < 0 ? 0 : n > high ? high : n; }

static void message(const char *text, bool error) {
    snprintf(status, sizeof(status), "%s", text);
    alert = error;
}

static bool save(const char *to, bool replace) {
    bool ok=terrain ? terrain_save(terrain,maps,to,replace,status) :
                      save_map(maps,to,&doc.map,replace ? &saved : NULL,status);
    if (!ok) {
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

static bool available(const char *dir, const char *file) {
    char path[1200];
    struct stat st;
    snprintf(path, sizeof(path), "%s/%s", dir, file);
    return !stat(path, &st);
}

static bool run(bool smoke) {
    map_t current;
    if ((dirty() && !save(name, exists)) ||
        (!terrain && !load_map(maps,name,doc.map.tft,&current,status))) {
        alert = true;
        return false;
    }
    if (terrain ? !terrain_current(terrain,maps,name) : memcmp(&doc.map,&current,sizeof(current))) {
        message("File changed. Reopen the map or use Save As.", true);
        return false;
    }
    if (!available(data,"War3.mpq") || (doc.map.tft && !available(data,"War3x.mpq"))) {
        message("Test Map needs your extracted game archives. Check -data.", true);
        return false;
    }
#ifdef BZ_PROJECT_EDITOR
    if (!project_refresh()) { message(project_error,true); return false; }
#endif
    if (!launch_game(base, data, name, doc.map.tft, smoke, low_load, status)) {
        alert = true;
        return false;
    }
    message("Test match running. You can keep editing.", false);
    return true;
}

static void list_files(void) {
    char dir[1200];
    snprintf(dir, sizeof(dir), "%s/Maps/Editor", maps);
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

static const char *filename(const char *path) {
    const char *base_name=path;
    for (const char *p=path;*p;p++) if (*p=='/' || *p=='\\') base_name=p+1;
    return base_name;
}

static bool suffix(const char *path, bool tft) {
    const char *dot=strrchr(path,'.');
    return dot && !strcasecmp(dot+1,ext(tft));
}

static void filter_catalog(void) {
    page=matches=selected=0;
    discard=false;
    for (int i=0;i<catalog_size;i++) {
        const char *path=catalog[i].path;
        if (!suffix(path,edition)) continue;
        const char *p=path;
        while (*p && strncasecmp(p,entry,strlen(entry))) p++;
        if (*p) results[matches++]=i;
    }
}

static void dialog(int action) {
    modal = action;
    entry[0] = 0;
    edition = doc.map.tft;
    discard = false;
    message("", false);
    dropped[0]=0;
    if (action == OPEN) list_files();
    if (action == IMPORT) {
        catalog_size=terrain_catalog(data,catalog,1024);
        filter_catalog();
    }
    if (action != NONE && action != QUIT) SDL_StartTextInput();
    else SDL_StopTextInput();
}

static void reset_view(void) {
    zoom = 15;
    pan_x = pan_y = 0;
}

static void set_terrain(terrain_t *next, bool owned) {
    terrain_free(terrain);
    terrain=next;
    if (next) media_retain(&next->book);
    selected_tile=tile_page=0;
    overlay=false;
    if (terrain) {
        memset(&doc,0,sizeof(doc));
        doc.map.tft=terrain->tft;
        exists=owned;
    }
    if (renderer) load_tiles(terrain,data);
    reset_view();
}

static bool open_saved(const char *stem, bool tft) {
    map_t selected_map;
    if (load_map(maps,stem,tft,&selected_map,status)) {
        set_terrain(NULL,false);
        memset(&doc,0,sizeof(doc));
        saved=doc.map=selected_map;
        media_retain(&doc.map.book);
        exists=true;
        return true;
    }
    char path[1200];
    snprintf(path,sizeof(path),"%s/Maps/Editor/%s.%s",maps,stem,ext(tft));
    terrain_t *next=terrain_open(path,NULL,tft,status);
    if (!next) return false;
    if (!next->project) {
        terrain_free(next);
        message("Drop that file into the editor to import a copy.",true);
        return false;
    }
    set_terrain(next,true);
    return true;
}

/* Loading an external file always starts a new project, including a second
 * import of a previously edited copy. Never use the original path as output. */
static bool import_map(const char *path, const char *pack, const char *stem) {
    bool tft=suffix(path,true);
    if (!tft && !suffix(path,false)) {
        message("Choose a .w3m or .w3x file.",true);
        return false;
    }
    char archive[1200];
    if (pack) snprintf(archive,sizeof(archive),"%s/%s",data,pack);
    terrain_t *next=terrain_open(pack ? archive : path,pack ? path : NULL,tft,status);
    if (!next) { alert=true; return false; }
    set_terrain(next,false);
    if (stem) strcpy(name,stem);
    else {
        char root[20]={0}, relative[96];
        int j=0;
        const char *dot=strrchr(path,'.');
        for (const char *p=filename(path);p<dot && j<19;p++)
            if (isalnum((unsigned char)*p)) root[j++]=*p;
        if (!j) strcpy(root,"Map");
        snprintf(name,sizeof(name),"%sEdit",root);
        for (int i=2;i<=9999;i++) {
            snprintf(relative,sizeof(relative),"Maps/Editor/%s.%s",name,ext(tft));
            if (!available(maps,relative)) break;
            snprintf(name,sizeof(name),"%sEdit%d",root,i);
        }
    }
    return true;
}

static void accept(void) {
    if (modal == QUIT) { quit = true; return; }
    if (modal==IMPORT) {
        if (!*dropped && !matches) { message("Choose a map first.",true); return; }
        if (changed() && !discard) {
            discard=true;
            message("Confirm again to discard unsaved changes.",true);
            return;
        }
        const catalog_item_t *item=&catalog[results[selected]];
        if (!import_map(*dropped ? dropped : item->path,*dropped ? NULL : item->pack,NULL)) return;
        dialog(NONE);
        message("Working on a copy. Save or press F5 to play.",false);
        return;
    }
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
    if (changed() && !discard) {
        discard = true;
        message("Unsaved changes. Confirm again to discard them.", true);
        return;
    }
    if (modal == OPEN) {
        if (!open_saved(entry,edition)) { alert=true; return; }
    } else {
        set_terrain(NULL,false);
        new_map(&doc, edition, false);
        media_reset();
        saved=doc.map;
        exists = false;
    }
    strcpy(name, entry);
    reset_view();
    dialog(NONE);
}

static void finish_stroke(void) {
    if (terrain) terrain_end(terrain);
    else end_stroke(&doc);
}

static void action(int id) {
    finish_stroke();
    drag = 0;
    if (id >= FILE_ROW) {
        if (modal==IMPORT && page+id-FILE_ROW<matches) selected=page+id-FILE_ROW;
        else if (modal==OPEN && id-FILE_ROW<6) strcpy(entry,files[id-FILE_ROW]);
        discard=false;
        return;
    }
    if (id >= TERRAIN_TOOL) {
        selected_tile=id-TERRAIN_TOOL;
        overlay=selected_tile>=T_BLOCK;
        message("",false);
        return;
    }
    if (id >= TOOL) { brush = id - TOOL; message("", false); return; }
    switch (id) {
#ifdef BZ_PROJECT_EDITOR
        case PROJECT:
            modal=PROJECT;
            browser_open();
            break;
#endif
        case LOW_LOAD:
            low_load=!low_load;
            message(low_load ? "Test Map uses a 30 FPS cap, 75% render scale and smaller texture levels." :
                               "Test Map uses your normal game settings.",false);
            break;
        case SPELLS:
            modal=SPELLS;
            spells_open(terrain ? &terrain->book : &doc.map.book,data);
            break;
        case QUIT: if (changed()) dialog(QUIT); else quit = true; break;
        case IMPORT: case NEW: case OPEN: case SAVE_AS: dialog(id); break;
        case SAVE: save(name, exists); break;
        case TEST: run(false); break;
        case UNDO: if (terrain ? terrain_undo(terrain) : undo(&doc)) message("Undone.", false); break;
        case REDO: if (terrain ? terrain_redo(terrain) : redo(&doc)) message("Redone.", false); break;
        case GRID: grid = !grid; break;
        case P1: case P2: doc.player = id-P1; break;
        case RACE: cycle_race(&doc); break;
        case SMALL: case MEDIUM: case LARGE: diameter = 1+2*(id-SMALL); break;
        case ROC: case TFT:
            edition = id == TFT;
            discard = false;
            if (modal == OPEN) list_files();
            if (modal == IMPORT) filter_catalog();
            break;
        case ACCEPT: accept(); break;
        case CANCEL: dialog(NONE); break;
        case RESET_VIEW: reset_view(); break;
        case BACK: if (page>0) { page-=9; selected=page; discard=false; } break;
        case NEXT: if (page+9<matches) { page+=9; selected=page; discard=false; } break;
        case PREV_TILE: if (tile_page) tile_page-=8; break;
        case NEXT_TILE: if (tile_page+8<terrain->tiles) tile_page+=8; break;
        case OVERLAY: overlay=!overlay; break;
    }
}

static bool inside(SDL_Rect r) {
    return mx >= r.x && my >= r.y && mx < r.x+r.w && my < r.y+r.h;
}

static SDL_Rect terrain_area(void) {
    int longest=SDL_max(terrain->width,terrain->height);
    int span=CANVAS*zoom/15;
    int w=SDL_max(1,terrain->width*span/longest),h=SDL_max(1,terrain->height*span/longest);
    return (SDL_Rect){LEFT+SDL_max(0,(CANVAS-w)/2)-pan_x, TOP+SDL_max(0,(CANVAS-h)/2)-pan_y,w,h};
}

static int cell_at_mouse(void) {
    if (!inside(canvas)) return -1;
    if (terrain) {
        SDL_Rect area=terrain_area();
        if (!inside(area)) return -1;
        int x=((mx-area.x+1)*terrain->width-1)/area.w;
        int y=terrain->height-1-((my-area.y+1)*terrain->height-1)/area.h;
        return y*terrain->width+x;
    }
    return (SIDE-1-(my-TOP+pan_y)/zoom)*SIDE + (mx-LEFT+pan_x)/zoom;
}

static SDL_Rect cell_rect(int cell) {
    if (terrain) {
        SDL_Rect r=terrain_area();
        int w=terrain->width,h=terrain->height,x=cell%w,y=h-1-cell/w;
        return (SDL_Rect){r.x+x*r.w/w,r.y+y*r.h/h,(x+1)*r.w/w-x*r.w/w,(y+1)*r.h/h-y*r.h/h};
    }
    return (SDL_Rect){LEFT+cell%SIDE*zoom-pan_x, TOP+(SIDE-1-cell/SIDE)*zoom-pan_y, zoom, zoom};
}

static int radius(int tool) {
    return tool < BRUSH_START || tool == BRUSH_TREE || tool == BRUSH_ERASE ? diameter/2 : 0;
}

static void stamp(int x, int y, int tool, bool preview) {
    int r = terrain ? diameter/2 : radius(tool);
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx*dx + dy*dy > r*r+r) continue;
            if (terrain) {
                int xx=x+dx,yy=y+dy;
                if (xx<0 || yy<0 || xx>=terrain->width || yy>=terrain->height) continue;
                if (preview) outline(cell_rect(yy*terrain->width+xx),GOLD);
                else terrain_paint(terrain,xx,yy,tool);
                continue;
            }
            if (x+dx < BORDER || x+dx >= SIDE-BORDER ||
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
    int width=terrain ? terrain->width : SIDE;
    if (terrain) {
        if (drag==SDL_BUTTON_RIGHT) {
            int tile=terrain_vertex(terrain,c%width,c/width)[4]&15;
            if (tile>=terrain->tiles) return;
            selected_tile=tile;
            tile_page=selected_tile/8*8;
            overlay=false;
            return;
        }
        tool=selected_tile;
    }
    if (last < 0) last = c;
    int x = last%width, y = last/width;
    int dx = c%width-x, dy = c/width-y;
    int steps = SDL_max(abs(dx), abs(dy));
    if (!steps || (!terrain && tool >= BRUSH_START && tool != BRUSH_TREE && tool != BRUSH_ERASE))
        stamp(c%width, c/width, tool, false);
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
    if (id >= TOOL && id < TERRAIN_TOOL) {
        int size = h-12;
        picture((SDL_Rect){x+6,y+6,size,size}, id-TOOL, doc.map.race[doc.player], 0);
        offset = size+14;
    } else if (id>=TERRAIN_TOOL && id<TERRAIN_TOOL+TILES) {
        tile_picture((SDL_Rect){x+5,y+5,h-10,h-10},id-TERRAIN_TOOL,0);
        offset=h+4;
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
    if (modal==IMPORT) {
        fill((SDL_Rect){222,86,740,672},PANEL);
        outline((SDL_Rect){222,86,740,672},LINE);
        label(250,110,TITLE,TEXT,"Import a map");
        label(250,153,BODY,MUTED,"Save a new copy in Maps/Editor. The original stays unchanged.");
        if (*dropped) {
            label(250,226,BOLD,GOLD,"Dropped file");
            char line[80];
            snprintf(line,sizeof(line),"%.65s",filename(dropped));
            label(250,266,TITLE,TEXT,line);
        } else {
            button(ROC,250,194,335,40,"Reign of Chaos",!edition);
            button(TFT,599,194,335,40,"The Frozen Throne",edition);
            fill((SDL_Rect){250,250,684,42},INK);
            label(263,261,BODY,*entry?TEXT:MUTED,*entry ? entry : "Type a name to search installed maps");
            for (int i=0;i<9 && page+i<matches;i++) {
                char row[96];
                const char *path=catalog[results[page+i]].path;
                snprintf(row,sizeof(row),"%.64s",path+5);
                button(FILE_ROW+i,250,307+34*i,684,32,row,selected==page+i);
            }
            button(BACK,250,624,105,37,"Previous",false);
            button(NEXT,829,624,105,37,"Next",false);
            char count[64];
            snprintf(count,sizeof(count),"%d - %d   /   %d maps",matches?page+1:0,SDL_min(page+9,matches),matches);
            label(500,632,BODY,MUTED,count);
        }
        label(250,671,BODY,alert?RED:MUTED,*status ? status : "You can also drop a loose .w3m or .w3x file into the window.");
        button(CANCEL,250,702,160,38,"Cancel   Esc",false);
        button(ACCEPT,704,702,230,38,discard ? "Discard and import" : "Import a copy",false);
        return;
    }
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

static void draw_terrain(void) {
    int x=780, c=cell_at_mouse();
    char info[120];
    SDL_Rect area=terrain_area();
    SDL_RenderSetClipRect(renderer,&canvas);
    fill(canvas,0x131e24);
    terrain_picture(terrain,area,canvas,overlay,grid);
    outline(area,0x857451);
    if (c>=0 && !modal) stamp(c%terrain->width,c/terrain->width,selected_tile,true);
    SDL_RenderSetClipRect(renderer,NULL);
    outline(canvas,LINE);
    if (area.y>TOP+45) {
        label(LEFT+16,area.y-42,BOLD,TEXT,doc.map.tft ? "The Frozen Throne" : "Reign of Chaos");
        snprintf(info,sizeof(info),"%d x %d tiles",terrain->width,terrain->height);
        label(LEFT+CANVAS-155,area.y-42,BODY,MUTED,info);
    }
    if (area.y+area.h<TOP+CANVAS-54) {
        int y=area.y+area.h+22;
        const char *names[]={"Player start","Gold mine","Units at zoom"};
        int colors[]={0x87dcff,GOLD,TEXT};
        for (int i=0;i<(overlay ? 2:3);i++) {
            int left=LEFT+18+i*190;
            fill((SDL_Rect){left,y+5,10,10},overlay ? (i ? 0xf7ba38 : 0xdc3c32) : colors[i]);
            label(left+20,y,BODY,MUTED,overlay ? (i ? "No construction":"Blocked") : names[i]);
        }
    }
    fill((SDL_Rect){762,TOP,398,CANVAS},PANEL);
    label(x,98,TITLE,TEXT,"Terrain");
    label(x+156,104,BODY,MUTED,"Size");
    for (int i=0;i<3;i++)
        button(SMALL+i,x+207+i*54,94,47,38,i==0 ? "1":i==1 ? "3":"5",diameter==i*2+1);
    for (int i=0;i<8 && i+tile_page<terrain->tiles;i++) {
        int index=i+tile_page;
        snprintf(info,sizeof(info),"%.14s",tile_name(index));
        button(TERRAIN_TOOL+index,x+i%2*184,148+i/2*49,178,42,info,selected_tile==index);
    }
    if (terrain->tiles>8) {
        button(PREV_TILE,x,346,112,32,"Previous",false);
        button(NEXT_TILE,x+274,346,88,32,"Next",false);
        label(x+161,352,BODY,MUTED,tile_page ? "2 / 2" : "1 / 2");
    }
    label(x,390,TITLE,TEXT,"Elevation");
    button(TERRAIN_TOOL+T_RAISE,x,430,178,42,"Raise",selected_tile==T_RAISE);
    button(TERRAIN_TOOL+T_LOWER,x+184,430,178,42,"Lower",selected_tile==T_LOWER);
    label(x,493,TITLE,TEXT,"Pathing");
    button(OVERLAY,x+214,487,148,38,overlay ? "Hide overlay" : "Show overlay",overlay);
    const char *tool[]={"Block movement","Allow movement","Block building","Allow building"};
    for (int i=0;i<4;i++)
        button(TERRAIN_TOOL+T_BLOCK+i,x+i%2*184,542+i/2*49,178,42,tool[i],selected_tile==T_BLOCK+i);
    if (overlay) {
        fill((SDL_Rect){x,659,11,11},RED);
        label(x+20,654,BODY,MUTED,"Blocked");
        fill((SDL_Rect){x+184,659,11,11},GOLD);
        label(x+204,654,BODY,MUTED,"No building");
    } else {
        snprintf(info,sizeof(info),"%d map files   /   %d x %d tiles",terrain->members,terrain->width,terrain->height);
        label(x,654,BODY,MUTED,info);
    }
    fill((SDL_Rect){x,702,362,1},LINE);
    button(UNDO,x,719,80,37,"Undo",false);
    button(REDO,x+87,719,77,37,"Redo",false);
    button(GRID,x+171,719,71,37,"Grid",grid);
    button(RESET_VIEW,x+249,719,113,37,"Fit map",false);
#ifdef BZ_PROJECT_EDITOR
    label(x,766,BOLD,GOLD,PROJECT_TITLE);
#else
    label(x,766,BODY,MUTED,doc.map.tft ? "The Frozen Throne" : "Reign of Chaos");
#endif
    snprintf(info,sizeof(info),"%d%%",zoom*100/15);
    label(x+285,766,BODY,MUTED,info);
    if (c>=0) snprintf(info,sizeof(info),"X %d   Y %d",c%terrain->width,c/terrain->width);
    else strcpy(info,"Map copy");
    label(24,811,BOLD,GOLD,info);
    button(LOW_LOAD,970,804,190,34,low_load ? "Low load    On" : "Low load    Off",low_load);
    SDL_RenderSetClipRect(renderer,&(SDL_Rect){165,803,793,38});
    label(168,811,BODY,alert ? RED : TEXT,*status ? status :
          "Left drag to paint      Right click to pick a tile      Wheel to zoom      Middle drag to pan");
    SDL_RenderSetClipRect(renderer,NULL);
}

static void draw(void) {
#ifdef BZ_PROJECT_EDITOR
    if (modal==PROJECT) { browser_draw(renderer); return; }
#endif
    if (modal==SPELLS) { spells_draw(renderer); return; }
    button_count = 0;
    char buf[128];
    fill((SDL_Rect){0,0,WIDTH,HEIGHT},INK);
    fill((SDL_Rect){0,0,WIDTH,62},PANEL);
#ifdef BZ_PROJECT_EDITOR
    button(PROJECT,24,11,149,40,"Project     F2",false);
#else
    label(24,15,TITLE,GOLD,"World Editor");
#endif
    snprintf(buf,sizeof(buf),"%s.%s%s",name,ext(doc.map.tft),dirty() ? " *" : "");
    SDL_RenderSetClipRect(renderer,&(SDL_Rect){185,5,206,48});
    label(185,20,BOLD,TEXT,buf);
    SDL_RenderSetClipRect(renderer,NULL);
    button(SPELLS,394,11,100,40,"Abilities",false);
    button(IMPORT,502,11,103,40,"Import",false);
    button(NEW,613,11,76,40,"New",false);
    button(OPEN,697,11,80,40,"Open",false);
    button(SAVE,785,11,76,40,"Save",false);
    button(SAVE_AS,869,11,96,40,"Save As",false);
    button(TEST,979,11,181,40,"Test Map       F5",false);
    if (terrain) {
        draw_terrain();
        if (modal) prompt();
        return;
    }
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
#ifdef BZ_PROJECT_EDITOR
    label(x,766,BOLD,GOLD,PROJECT_TITLE);
#else
    label(x,766,BODY,MUTED,doc.map.tft ? "The Frozen Throne" : "Reign of Chaos");
#endif
    label(x+254,766,BODY,MUTED,"48 x 48");
    int c = cell_at_mouse();
    if (c >= 0) snprintf(buf,sizeof(buf),"X %02d   Y %02d",c%SIDE,c/SIDE);
    else strcpy(buf,"Overview");
    label(24,811,BOLD,GOLD,buf);
    button(LOW_LOAD,970,804,190,34,low_load ? "Low load    On" : "Low load    Off",low_load);
    SDL_RenderSetClipRect(renderer,&(SDL_Rect){165,803,793,38});
    label(168,811,BODY,alert ? RED : TEXT,*status ? status :
          "Left drag to paint      Right drag to erase objects      Wheel to zoom      Middle drag to pan");
    SDL_RenderSetClipRect(renderer,NULL);
    if (modal) prompt();
}

static void key(SDL_KeyboardEvent e) {
    SDL_Keycode k = e.keysym.sym;
    if (modal) {
        if (k == SDLK_ESCAPE) action(CANCEL);
        else if (k == SDLK_RETURN && !e.repeat) action(ACCEPT);
        else if (k == SDLK_BACKSPACE && *entry) {
            entry[strlen(entry)-1]=0; discard=false;
            if (modal==IMPORT) filter_catalog();
        } else if (modal==IMPORT && !*dropped) {
            if (k==SDLK_PAGEUP) action(BACK);
            if (k==SDLK_PAGEDOWN) action(NEXT);
            if (k==SDLK_UP || k==SDLK_DOWN) {
                if (matches) selected=clamp(selected+(k==SDLK_UP ? -1:1),matches-1);
                page=selected/9*9;
                discard=false;
            }
        }
        return;
    }
    if (e.keysym.mod & (KMOD_CTRL|KMOD_GUI)) {
        if (k == SDLK_z) action(e.keysym.mod & KMOD_SHIFT ? REDO : UNDO);
        if (k == SDLK_y) action(REDO);
        if (k == SDLK_s) action(e.keysym.mod & KMOD_SHIFT ? SAVE_AS : SAVE);
        if (k == SDLK_n) action(NEW);
        if (k == SDLK_o) action(OPEN);
        if (k == SDLK_i) action(IMPORT);
        if (k == SDLK_b) action(SPELLS);
        if (k == SDLK_l && !e.repeat) action(LOW_LOAD);
    } else if (k == SDLK_F5 && !e.repeat) action(TEST);
#ifdef BZ_PROJECT_EDITOR
    else if (k == SDLK_F2 && !e.repeat) action(PROJECT);
#endif
    else if (k == SDLK_g) action(GRID);
    else if (k == SDLK_HOME) action(RESET_VIEW);
}

static void event(SDL_Event e) {
#ifdef BZ_PROJECT_EDITOR
    if (modal==PROJECT) {
        if (browser_event(&e)) dialog(NONE);
        if (e.type==SDL_QUIT) action(QUIT);
        return;
    }
#endif
    if (modal==SPELLS) {
        spellResult_t result=spells_event(&e);
        if (e.type==SDL_DROPFILE) SDL_free(e.drop.file);
        if (result==SPELL_APPLY || result==SPELL_TEST) {
            if (terrain) terrain_edit_book(terrain,spells_draft());
            else edit_book(&doc,spells_draft());
            dialog(NONE);
            message("Abilities applied. Save or press F5 to play.",false);
            if (result==SPELL_TEST) action(TEST);
        } else if (result==SPELL_DISCARD) dialog(NONE);
        return;
    }
    if (e.type==SDL_DROPFILE) {
        if (e.drop.file && strlen(e.drop.file)<sizeof(dropped)) {
            action(IMPORT);
            strcpy(dropped,e.drop.file);
            SDL_StopTextInput();
        } else message("Map path is too long.",true);
        SDL_free(e.drop.file);
    }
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
        if (modal==IMPORT) filter_catalog();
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
        finish_stroke();
        drag = 0;
    }
    if (e.type == SDL_MOUSEMOTION) {
        if (drag == SDL_BUTTON_MIDDLE) {
            SDL_Rect r=terrain ? terrain_area() : (SDL_Rect){0,0,zoom*SIDE,zoom*SIDE};
            pan_x=clamp(pan_x+mx-e.motion.x,SDL_max(0,r.w-CANVAS));
            pan_y=clamp(pan_y+my-e.motion.y,SDL_max(0,r.h-CANVAS));
        }
        mx = e.motion.x; my = e.motion.y;
        if (drag && drag != SDL_BUTTON_MIDDLE) stroke();
    }
    if (e.type==SDL_MOUSEWHEEL && modal==IMPORT && !*dropped) action(e.wheel.y>0 ? BACK:NEXT);
    if (e.type == SDL_MOUSEWHEEL && !modal && inside(canvas)) {
        if (terrain) {
            SDL_Rect old=terrain_area();
            zoom=15+clamp(zoom-15+5*e.wheel.y,225);
            SDL_Rect next=terrain_area();
            pan_x=clamp((mx-old.x)*next.w/old.w-mx+LEFT,SDL_max(0,next.w-CANVAS));
            pan_y=clamp((my-old.y)*next.h/old.h-my+TOP,SDL_max(0,next.h-CANVAS));
            return;
        }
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
    bool tft = false, smoke = false, example = false, spell_demo=false, panel_capture=false;
    const char *output=NULL, *stem=NULL, *source=NULL;
    atexit(media_reset);
#ifdef BZ_PROJECT_EDITOR
    int startup=project_start(argc,(const char *const *)argv);
    if (startup>=0) return startup;
    bool show_catalog=false;
    char initial[NAME_SIZE];
    size_t len=strlen(project.entry)-4;
    memcpy(initial,project.entry,len);
    initial[len]=0;
    tft=project.entry[len+3]=='x';
    maps=project.root;
#else
    data = "data/Warcraft III";
#endif
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-data") && i+1 < argc) data = argv[++i];
#ifdef BZ_PROJECT_EDITOR
        else if (!strcmp(argv[i], "-project") && i+1<argc) i++;
        else if (!strcmp(argv[i], "--catalog")) show_catalog=true;
#endif
        else if (!strcmp(argv[i], "-map") && i+1 < argc) stem = argv[++i];
        else if (!strcmp(argv[i], "-import") && i+1 < argc) source=argv[++i];
        else if (!strcmp(argv[i], "-tft")) tft = true;
        else if (!strcmp(argv[i], "-roc")) tft = false;
        else if (!strcmp(argv[i], "--low-load")) low_load=true;
        else if (!strcmp(argv[i], "--spell-demo")) spell_demo=true;
        else if (!strcmp(argv[i], "--spells")) panel_capture=true;
        else if (!strcmp(argv[i], "--example")) example = true;
        else if (!strcmp(argv[i], "--smoke")) smoke = true;
        else if (!strcmp(argv[i], "--capture") && i+1 < argc) output = argv[++i];
        else {
            fprintf(stderr,"worldeditor -data DIR [-roc|-tft] [-map NAME] [-import PATH] [--low-load] [--spell-demo] [--spells] [--example|--smoke|--capture FILE.bmp]\n");
            return 2;
        }
    }
#ifdef BZ_PROJECT_EDITOR
    data=project_data();
#endif
    if ((stem && !valid_name(stem)) || !*data || strlen(data) > 900) return 2;
    if (spell_demo) {
        if (source) return 2;
        if (!stem) stem="SpellLab";
    }
#ifdef BZ_PROJECT_EDITOR
    if (!stem && !source) stem=initial;
#else
    maps=data;
#endif
    base=SDL_GetBasePath();
    if (!base) return 1;
    char path[1152];
    if (source) {
        const char *pack=NULL;
        struct stat st;
        if (stat(source,&st)) {
            catalog_size=terrain_catalog(data,catalog,1024);
            for (int i=0;i<catalog_size;i++)
                if (!strcasecmp(source,catalog[i].path)) pack=catalog[i].pack;
        }
        if (!import_map(source,pack,stem)) { fprintf(stderr,"%s\n",status); return 1; }
    } else {
        strcpy(name,stem ? stem : "AlderFord");
        snprintf(path,sizeof(path),"Maps/Editor/%s.%s",name,ext(tft));
        if (available(maps,path)) {
            if (!open_saved(name,tft)) {
                fprintf(stderr,"%s\n",status);
                if (example || smoke || output) return 1;
                new_map(&doc,tft,true);
                message("Existing file is protected. Use Open or Save As.",true);
            }
        } else {
            new_map(&doc,tft,true);
            if (spell_demo) {
                for (int i=0;i<ORE_SLOTS;i++) ore_preset(&doc.map.book,i,i);
                int start=find_start(&doc.map,0);
                doc.map.object[start+2*SIDE]=BRUSH_RANGED;
                doc.map.object[start+2*SIDE+4]=BRUSH_FIGHTER+OWNER;
                doc.map.object[start+3*SIDE+5]=BRUSH_FIGHTER+OWNER;
            }
        }
        saved=doc.map;
    }
    snprintf(path,sizeof(path),"%s/Maps/Editor/%s.%s",maps,name,ext(doc.map.tft));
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
        terrain_free(terrain);
        SDL_free((void *)base);
        puts(path);
        return 0;
    }
    if (!available(data,"War3.mpq")) message("No War3.mpq found. Set -data to the extracted archive folder.",true);
    if (SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr,"%s\n",SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
    SDL_Rect bounds;
    float scale=1.0f;
    if (!output && !SDL_GetDisplayUsableBounds(0,&bounds) && bounds.w>64 && bounds.h>96) {
        scale=SDL_min(scale,SDL_min((bounds.w-32)/(float)WIDTH,(bounds.h-64)/(float)HEIGHT));
    }
    SDL_Window *window = SDL_CreateWindow(EDITOR_TITLE,SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,(int)(WIDTH*scale),(int)(HEIGHT*scale),output ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE);
    if (window) renderer = SDL_CreateRenderer(window,-1,output ? SDL_RENDERER_SOFTWARE : 0);
    if (!renderer || SDL_RenderSetLogicalSize(renderer,WIDTH,HEIGHT) || !load_art(renderer,base,data)) {
        fprintf(stderr,"Could not initialize editor window or fonts: %s\n",SDL_GetError());
        return 1;
    }
    load_tiles(terrain,data);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    SDL_StopTextInput();
#ifdef BZ_PROJECT_EDITOR
    if (show_catalog) action(PROJECT);
    else
#endif
    if (panel_capture) action(SPELLS);
    int result = 0;
    bool redraw=true;
    while (!quit) {
        if (redraw) draw();
        if (output) {
            if (!capture(output)) { fprintf(stderr,"%s\n",SDL_GetError()); result = 1; }
            break;
        }
        if (redraw) SDL_RenderPresent(renderer);
        SDL_Event e;
        redraw=SDL_WaitEventTimeout(&e,100)!=0;
        if (redraw) {
            event(e);
            /* Drain consecutive motion samples before rendering large maps.
             * A button or keyboard event may change the active set of controls. */
            while (e.type==SDL_MOUSEMOTION && SDL_PeepEvents(&e,1,SDL_PEEKEVENT,
                   SDL_FIRSTEVENT,SDL_LASTEVENT)==1 && e.type==SDL_MOUSEMOTION && SDL_PollEvent(&e))
                event(e);
        }
        int state = poll_game();
        if (state<0 || state==2) redraw=true;
        if (state == 2) message("Test match closed.",false);
        if (state < 0) message("Test match failed. Check the game log.",true);
    }
    terrain_free(terrain);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_free((void *)base);
    SDL_Quit();
    return result;
}
