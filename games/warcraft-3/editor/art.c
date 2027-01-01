#include "desktop.h"
#include "media.h"
#include "common/mpq.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "renderer/stb/stb_truetype.h"

#define ATLAS 512 /* Font atlas edge length, in pixels. */
typedef struct {
    SDL_Texture *texture;
    stbtt_bakedchar glyphs[95];
    int baseline;
} typeface_t;
static typeface_t faces[3];
static SDL_Texture *icons[4][BRUSH_ERASE];
static SDL_Renderer *screen;
static SDL_Texture *spell_icons[4];
void spell_icon(SDL_Rect box, int art) {
    static const int colors[]={0xb36b33,0xb75129,0x589f73,0x528ebd};
    if (spell_icons[art]) SDL_RenderCopy(screen,spell_icons[art],NULL,&box);
    else fill(box,colors[art]);
}

static bool load_font(const char *base, int face, int size) {
    char path[2048];
    size_t length;
    snprintf(path, sizeof(path), "%sfonts/Barlow-%s.ttf", base, face == BODY ? "Medium" : "Bold");
    unsigned char *file = SDL_LoadFile(path, &length);
    if (!file) return false;
    typeface_t *f = &faces[face];
    static unsigned char alpha[ATLAS*ATLAS];
    static uint32_t pixels[ATLAS*ATLAS];
    int rows = stbtt_BakeFontBitmap(file, 0, size, alpha, ATLAS, ATLAS, 32, 95, f->glyphs);
    SDL_free(file);
    if (rows <= 0) return false;
    for (int i = 0; i < ATLAS*ATLAS; i++) pixels[i] = 0xffffffu | (uint32_t)alpha[i] << 24;
    f->baseline = size * 3/4;
    f->texture = SDL_CreateTexture(screen, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, ATLAS, ATLAS);
    return f->texture && !SDL_UpdateTexture(f->texture, NULL, pixels, ATLAS*4) &&
           !SDL_SetTextureBlendMode(f->texture, SDL_BLENDMODE_BLEND);
}

int label(int x, int y, int face, int color, const char *text) {
    typeface_t *f = &faces[face];
    float left = x, base = y + f->baseline;
    SDL_SetTextureColorMod(f->texture, color>>16, color>>8, color);
    for (; *text; text++) {
        if (*text < 32 || *text > 126) continue;
        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(f->glyphs, ATLAS, ATLAS, *text-32, &left, &base, &q, 1);
        SDL_Rect src = {q.s0*ATLAS, q.t0*ATLAS, q.x1-q.x0, q.y1-q.y0};
        SDL_Rect dst = {q.x0, q.y0, src.w, src.h};
        SDL_RenderCopy(screen, f->texture, &src, &dst);
    }
    return left;
}

void fill(SDL_Rect rect, int color) {
    SDL_SetRenderDrawColor(screen, color>>16, color>>8, color, 255);
    SDL_RenderFillRect(screen, &rect);
}
void outline(SDL_Rect rect, int color) {
    SDL_SetRenderDrawColor(screen, color>>16, color>>8, color, 255);
    SDL_RenderDrawRect(screen, &rect);
}

static SDL_Texture *decode(const unsigned char *file, uint32_t size) {
    mediaPixels_t image=media_decode(file,size);
    if (!image.rgba) return NULL;
    SDL_Texture *tex=SDL_CreateTexture(screen,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,image.width,image.height);
    if (tex && SDL_UpdateTexture(tex,NULL,image.rgba,image.width*4)) {
        SDL_DestroyTexture(tex);
        tex=NULL;
    }
    free(image.rgba);
    return tex;
}

/* Cache previews by content key, so edits and undo cannot leave a stale icon. */
void imported_icon(SDL_Rect box, const oreMedia_t *icon, int slot) {
    static char keys[ORE_SLOTS][28];
    static SDL_Texture *textures[ORE_SLOTS];
    if (strcmp(keys[slot],icon->file)) {
        uint32_t n;
        const uint8_t *bytes=media_bytes(icon->file,&n);
        if (textures[slot]) SDL_DestroyTexture(textures[slot]);
        textures[slot]=decode(bytes,n);
        if (textures[slot]) SDL_SetTextureBlendMode(textures[slot],SDL_BLENDMODE_BLEND);
        else fprintf(stderr,"Cannot preview imported icon %s\n",icon->file);
        strcpy(keys[slot],icon->file);
    }
    if (textures[slot]) SDL_RenderCopy(screen,textures[slot],NULL,&box);
    else fill(box,0xc94e65);
}

static SDL_Texture *blp(handle_t arc, const char *folder, const char *name) {
    char path[256];
    handle_t file;
    snprintf(path, sizeof(path), "%s%s.blp", folder, name);
    if (!SFileOpenFileEx(arc, path, 0, &file)) return NULL;
    uint32_t len = SFileGetFileSize(file, NULL), got;
    unsigned char *buf = len <= 4*1024*1024 ? malloc(len) : NULL;
    SDL_Texture *tex = NULL;
    if (buf && SFileReadFile(file, buf, len, &got, NULL) && got == len) tex = decode(buf, len);
    free(buf);
    SFileCloseFile(file);
    if (!tex) fprintf(stderr, "Cannot load palette art %s\n", path);
    return tex;
}

bool load_art(SDL_Renderer *renderer, const char *base, const char *data) {
    static const char *tiles[] = {"Grass", "Dirt", "DirtGrass", "DirtRough", "Rock"};
    static const char *units[][5] = {
        {"TownHall","Peasant","Footman","Rifleman","HumanBarracks"},
        {"GreatHall","Peon","Grunt","Headhunter","Barracks"},
        {"Necropolis","Acolyte","Ghoul","CryptFiend","Crypt"},
        {"TreeOfLife","Wisp","Archer","Huntress","AncientOfTheEarth"}
    };
    const char *buttons = "ReplaceableTextures/CommandButtons/BTN";
    screen = renderer;
    if (!load_font(base, BODY, 19) || !load_font(base, BOLD, 19) || !load_font(base, TITLE, 28))
        return false;
    handle_t archive;
    char path[2048];
    snprintf(path, sizeof(path), "%s/War3.mpq", data);
    if (!SFileOpenArchive(path, 0, 0, &archive)) {
        fprintf(stderr, "Missing %s, using palette swatches.\n", path);
        return true;
    }
    for (int i = 0; i < 5; i++)
        icons[0][i] = blp(archive, "TerrainArt/LordaeronSummer/Lords_", tiles[i]);
    const char *spell_names[]={"FireBolt","BreathOfFire","HealingWave","ChainLightning"};
    for (int i=0;i<4;i++) spell_icons[i]=blp(archive,buttons,spell_names[i]);
    icons[0][BRUSH_MINE] = blp(archive, buttons, "GoldMine");
    for (int r = 0; r < 4; r++) {
        icons[r][BRUSH_START] = blp(archive, buttons, units[r][0]);
        for (int j = 0; j < 4; j++) icons[r][BRUSH_WORKER+j] = blp(archive, buttons, units[r][j+1]);
    }
    SFileCloseArchive(archive);
    return true;
}

static void disk(int x, int y, int r, int color) {
    SDL_SetRenderDrawColor(screen, color>>16, color>>8, color, 255);
    for (int row = -r; row <= r; row++) {
        int width = (int)sqrt(r*r-row*row);
        SDL_RenderDrawLine(screen, x-width, y+row, x+width, y+row);
    }
}

void picture(SDL_Rect box, int brush, int race, int variation) {
    const int swatch[] = {0x4d853a,0x875839,0x767237,0x68452b,0x827b71,0x246394,
                          0x99502f,0xe0b640,0x206833,0x4b8984,0x8f433a,0x956331,0x8d7862,0x586471};
    int size = box.w;
    if (brush == BRUSH_TREE) {
        int x = box.x+size/2, y = box.y+size/2;
        disk(x, y+size/6, size/2, 0x0f281d);
        disk(x, y, size/2, variation%3 ? 0x19411d : 0x1c5022);
        disk(x-size/8, y-size/8, size/3, variation%2 ? 0x397729 : 0x4b822d);
        disk(x-size/7, y-size/5, size/5, 0x719637);
        return;
    }
    if (brush == BRUSH_WATER) {
        fill(box, 0x1c5d86 + (variation%4)*0x010305);
        fill((SDL_Rect){box.x+size/6,box.y+size/3+variation%(size/3),size/2,1},0x4088aa);
        return;
    }
    SDL_Texture *tex = brush == BRUSH_ERASE ? NULL : icons[brush <= BRUSH_TREE && brush != BRUSH_START ? 0 : race][brush];
    if (tex) {
        SDL_Rect tile = {0,0,64,64};
        SDL_RenderCopy(screen, tex, brush < BRUSH_WATER ? &tile : NULL, &box);
    } else {
        fill(box, swatch[brush]);
        if (brush == BRUSH_ERASE) {
            SDL_SetRenderDrawColor(screen, 255, 230, 204, 255);
            SDL_RenderDrawLine(screen, box.x+6,box.y+6,box.x+size-7,box.y+size-7);
            SDL_RenderDrawLine(screen, box.x+size-7,box.y+6,box.x+6,box.y+size-7);
        }
    }
}

/* Terrain.slk maps local four-character tile IDs to tileset-specific atlases. */
typedef struct {
    char folder[128], file[64], name[64];
    SDL_Texture *atlas;
    int cell;
    bool extended;
} palette_t;
static palette_t palette[TILES];
static bool material_preview;

static void read_tiles(const terrain_t *m, handle_t arc) {
    handle_t file;
    if (!SFileOpenFileEx(arc,"TerrainArt/Terrain.slk",0,&file)) return;
    uint32_t size=SFileGetFileSize(file,NULL), got;
    char *buf=size<2*1024*1024 ? malloc(size+1) : NULL;
    if (buf && SFileReadFile(file,buf,size,&got,NULL) && got==size) {
        buf[size]=0;
        palette_t *tile=NULL;
        for (char *line=strtok(buf,"\r\n");line;line=strtok(NULL,"\r\n")) {
            if (strncmp(line,"C;X",3)) continue;
            int column=atoi(line+3);
            if (column==1) tile=NULL;
            char *k=strstr(line,";K\"");
            if (!k) continue;
            k+=3;
            char *end=strchr(k,'"');
            if (!end) continue;
            *end=0;
            if (column==1) {
                for (int i=0;i<m->tiles;i++)
                    if (!strcmp(k,m->id[i])) tile=&palette[i];
            } else if (tile && column==3 && strlen(k)<sizeof(tile->folder)-2) {
                snprintf(tile->folder,sizeof(tile->folder),"%s/",k);
            } else if (tile && column==4 && strlen(k)<sizeof(tile->file)) {
                strcpy(tile->file,k);
            } else if (tile && column==5 && strlen(k)<sizeof(tile->name)) {
                strcpy(tile->name,k);
            }
        }
    }
    free(buf);
    SFileCloseFile(file);
}

void load_tiles(const terrain_t *m, const char *data) {
    for (int i=0;i<TILES;i++) if (palette[i].atlas) SDL_DestroyTexture(palette[i].atlas);
    memset(palette,0,sizeof(palette));
    material_preview=false;
    if (!m) return;
    for (int i=0;i<m->tiles;i++) strcpy(palette[i].name,m->id[i]);
    const char *packs[]={"War3.mpq","War3x.mpq","War3Patch.mpq"};
    for (int j=0;j<3;j++) {
        char path[1200];
        handle_t arc;
        if (!m->tft && j==1) continue;
        snprintf(path,sizeof(path),"%s/%s",data,packs[j]);
        if (!SFileOpenArchive(path,0,0,&arc)) continue;
        handle_t marker;
        if (SFileOpenFileEx(arc,"TerrainArt/GroundEdges.txt",0,&marker)) {
            char text[8]={0};
            uint32_t got=0;
            if (SFileReadFile(marker,text,sizeof(text),&got,NULL) && got==sizeof(text))
                material_preview=!memcmp(text,"blend-v1",8) || !memcmp(text,"bank-v1",7);
            SFileCloseFile(marker);
        }
        read_tiles(m,arc);
        for (int i=0;i<m->tiles;i++) {
            palette_t *t=&palette[i];
            if (!*t->file) continue;
            SDL_Texture *tex=blp(arc,t->folder,t->file);
            if (!tex) continue;
            if (t->atlas) SDL_DestroyTexture(t->atlas);
            t->atlas=tex;
            int w,h;
            SDL_QueryTexture(tex,NULL,NULL,&w,&h);
            t->cell=h/4;
            t->extended=w>h;
        }
        SFileCloseArchive(arc);
    }
    if (material_preview) {
        for (int i=0;i<m->tiles;++i) {
            palette_t const *t=&palette[i];
            if (t->atlas && t->extended)
                SDL_SetTextureBlendMode(t->atlas,SDL_BLENDMODE_BLEND);
        }
    }
}

const char *tile_name(int index) {
    return palette[index].name;
}

void tile_picture(SDL_Rect box, int index, int variation) {
    const palette_t *t=&palette[index];
    if (!t->atlas || !t->cell) {
        static const int fallback[]={0x936f50,0x806149,0x858342,0x787872,0x427339,0x345638};
        fill(box,fallback[index%6]);
        return;
    }
    int cell=t->extended && variation<16 ? variation : 0;
    int x=cell%4+(t->extended && variation<16 ? 4 : 0);
    SDL_Rect src={x*t->cell,cell/4*t->cell,t->cell,t->cell};
    SDL_RenderCopy(screen,t->atlas,&src,&box);
}

/* The map grows north from its south-west corner. Blend the two or
 * more authored materials on this quad using the client's bit ordering.
 * Leave palette buttons, the active brush and pathing display alone. */
static void terrain_ground(const terrain_t *m, SDL_Rect dst, int x, int y) {
    const uint8_t *sw=terrain_vertex(m,x,y);
    const uint8_t *nw=terrain_vertex(m,x,y+1);
    int const id[]={sw[4]&15,sw[11]&15,nw[4]&15,nw[11]&15};
    unsigned used=0;
    for (int i=0;i<4;++i) used|=1u<<id[i];
    for (int layer=0;layer<m->tiles;++layer) {
        if (!(used&(1u<<layer))) continue;
        palette_t const *t=&palette[layer];
        if (!(used&((1u<<layer)-1u))) {
            tile_picture(dst,layer,sw[5]&31);
            continue;
        }
        int const mask=(id[0]>=layer?2:0)|(id[1]>=layer?1:0)|
                       (id[2]>=layer?8:0)|(id[3]>=layer?4:0);
        if (!t->atlas || !t->extended || t->cell<4) continue;
        int const inset=(t->cell+20)/40;
        SDL_Rect src={(mask%4)*t->cell+inset,(mask/4)*t->cell+inset,
                      t->cell-2*inset,t->cell-2*inset};
        SDL_RenderCopy(screen,t->atlas,&src,&dst);
    }
}

static int elevation(const uint8_t *v) {
    return v[0]+v[1]*256+((v[6]&15)-2)*512;
}

static void tint(SDL_Rect box, int rgb, int alpha) {
    SDL_SetRenderDrawColor(screen,rgb>>16,rgb>>8,rgb,alpha);
    SDL_RenderFillRect(screen,&box);
}

static SDL_Rect location(SDL_Rect area, int x, int y, const terrain_t *m) {
    int left=x*area.w/m->width, top=(m->height-1-y)*area.h/m->height;
    return (SDL_Rect){area.x+left,area.y+top,(x+1)*area.w/m->width-left,
                      (m->height-y)*area.h/m->height-top};
}

void terrain_picture(const terrain_t *m, SDL_Rect area, SDL_Rect clip, bool pathing, bool grid) {
    int x0=SDL_max(0,(clip.x-area.x)*m->width/area.w-1);
    int x1=SDL_min(m->width,(clip.x+clip.w-area.x)*m->width/area.w+2);
    int y0=SDL_max(0,m->height-(clip.y+clip.h-area.y)*m->height/area.h-2);
    int y1=SDL_min(m->height,m->height-(clip.y-area.y)*m->height/area.h+1);
    for (int y=y0;y<y1;y++) for (int x=x0;x<x1;x++) {
        SDL_Rect r=location(area,x,y,m);
        const uint8_t *v=terrain_vertex(m,x,y);
        int h=elevation(v);
        int slope=elevation(terrain_vertex(m,x,y+1))-elevation(v+7);
        int depth=v[2]+(v[3]&63)*256-h-358;
        if (material_preview) terrain_ground(m,r,x,y);
        else tile_picture(r,v[4]&15,v[5]&31);
        if ((v[4]&64) && depth>0)
            tint(r,depth>190 ? 0x184473 : 0x308399,SDL_min(238,100+depth));
        if (slope) tint(r,slope>0 ? 0x0c0e0e : 0xffedca,SDL_min(138,abs(slope)/3));
        if ((v[3]&64) || (v[4]&128)) tint(r,0x0b161e,125);
        if (m->markers[y*m->width+x]==MARK_TREE) {
            if (r.w<7) tint(r,0x103423,174);
            else picture(r,BRUSH_TREE,0,(x*7+y*13)%17);
        }
        if (pathing) {
            for (int j=0;j<4;j++) for (int i=0;i<4;i++) {
                int flags=m->path[(4*y+j)*4*m->width+4*x+i];
                if (!(flags&10)) continue;
                int a=i*r.w/4,b=(3-j)*r.h/4;
                SDL_Rect sub={r.x+a,r.y+b,(i+1)*r.w/4-a,(4-j)*r.h/4-b};
                if (sub.w && sub.h) tint(sub,flags&2 ? 0xdc3c32 : 0xf7ba38,118);
            }
        }
        if (grid && r.w>=7) {
            SDL_SetRenderDrawColor(screen,7,13,16,87);
            SDL_RenderDrawRect(screen,&r);
        }
    }
    if (pathing) return;
    for (int y=y0;y<y1;y++) for (int x=x0;x<x1;x++) {
        int mark=m->markers[y*m->width+x];
        if (mark<MARK_MINE) continue;
        SDL_Rect r=location(area,x,y,m);
        int cx=r.x+r.w/2,cy=r.y+r.h/2;
        if (mark==MARK_UNIT) {
            if (r.w>6) {
                disk(cx,cy,3,0x122029);
                disk(cx,cy,2,0xfaede1);
            }
        } else {
            int size=mark==MARK_START ? 10 : 6;
            disk(cx,cy,size+2,0x101d21);
            disk(cx,cy,size,mark==MARK_START ? 0x87dcff : 0xffce60);
            disk(cx,cy,size-3,mark==MARK_START ? 0x2c7099 : 0x794723);
        }
    }
}
