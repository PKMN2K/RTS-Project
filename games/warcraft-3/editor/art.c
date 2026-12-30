#include "desktop.h"
#include "common/mpq.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_JPEG
#define STBI_MAX_DIMENSIONS 1024
#define STB_IMAGE_IMPLEMENTATION
#define STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS
#include "renderer/stb/stb_image.h"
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

static uint32_t le32(const unsigned char *p) {
    return p[0] | p[1]<<8 | p[2]<<16 | (uint32_t)p[3]<<24;
}

/* The desktop palette only uses the first JPEG mip of the classic BLP1 art. */
static SDL_Texture *decode(const unsigned char *file, uint32_t size) {
    if (size < 160 || memcmp(file, "BLP1", 4) || le32(file+4)) return NULL;
    uint32_t offset = le32(file+28), len = le32(file+92), header = le32(file+156);
    if (header > size-160 || offset < 160+header || offset > size || len > size-offset) return NULL;
    unsigned char *jpeg = malloc(header+len);
    if (!jpeg) return NULL;
    memcpy(jpeg, file+160, header);
    memcpy(jpeg+header, file+offset, len);
    int w, h;
    unsigned char *rgba = stbi_load_from_memory(jpeg, header+len, &w, &h, NULL, 4);
    free(jpeg);
    if (!rgba) return NULL;
    SDL_Texture *tex = SDL_CreateTexture(screen, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (tex && SDL_UpdateTexture(tex, NULL, rgba, w*4)) {
        SDL_DestroyTexture(tex);
        tex = NULL;
    }
    stbi_image_free(rgba);
    return tex;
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
