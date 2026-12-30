#ifndef WC3_EDITOR_DESKTOP_H
#define WC3_EDITOR_DESKTOP_H
#include "editor.h"
#include "terrain.h"
#include <SDL2/SDL.h>

enum { BODY, BOLD, TITLE };
bool load_art(SDL_Renderer *renderer, const char *base, const char *data);
void fill(SDL_Rect rect, int color);
void outline(SDL_Rect rect, int color);
int label(int x, int y, int face, int color, const char *text);
void load_tiles(const terrain_t *map, const char *data);
const char *tile_name(int index);
void tile_picture(SDL_Rect box, int index, int variation);
void terrain_picture(const terrain_t *map, SDL_Rect area, SDL_Rect clip, bool pathing, bool grid);
void imported_icon(SDL_Rect box, const oreMedia_t *icon, int slot);
void spell_icon(SDL_Rect box, int art);
void picture(SDL_Rect box, int brush, int race, int variation);
bool launch_game(const char *base, const char *data, const char *name, bool tft, bool smoke, bool low_load, char *error);
int poll_game(void);
#endif
