#ifndef STAR_WARS_BROWSER_H
#define STAR_WARS_BROWSER_H
#include <SDL2/SDL.h>
#include <stdbool.h>

void browser_open(void);
void browser_draw(SDL_Renderer *renderer);
bool browser_event(const SDL_Event *event);
#endif
