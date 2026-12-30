#ifndef WC3_EDITOR_SPELL_PANEL_H
#define WC3_EDITOR_SPELL_PANEL_H
#include "desktop.h"

typedef enum { SPELL_EDITING, SPELL_APPLY, SPELL_TEST, SPELL_DISCARD } spellResult_t;
void spells_open(const oreBook_t *book, const char *data);
const oreBook_t *spells_draft(void);
void spells_draw(SDL_Renderer *renderer);
spellResult_t spells_event(const SDL_Event *event);
#endif
