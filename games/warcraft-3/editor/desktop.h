#ifndef WC3_EDITOR_DESKTOP_H
#define WC3_EDITOR_DESKTOP_H
#include "editor.h"
#include <SDL2/SDL.h>

enum { BODY, BOLD, TITLE };
bool load_art(SDL_Renderer *renderer, const char *base, const char *data);
void fill(SDL_Rect rect, int color);
void outline(SDL_Rect rect, int color);
int label(int x, int y, int face, int color, const char *text);
void picture(SDL_Rect box, int brush, int race, int variation);
bool launch_game(const char *base, const char *data, const char *name, bool tft, bool smoke, char *error);
int poll_game(void);
#endif
