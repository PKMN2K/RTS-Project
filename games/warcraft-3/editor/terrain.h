#ifndef WC3_EDITOR_TERRAIN_H
#define WC3_EDITOR_TERRAIN_H
#include "editor.h"

#define TILES 16 /* Low nibble in each W3E vertex. */
enum { T_RAISE = TILES, T_LOWER, T_BLOCK, T_ALLOW, T_NO_BUILD, T_BUILD };
enum { MARK_TREE = 1, MARK_MINE, MARK_START, MARK_UNIT };
typedef struct terrain_state_s terrain_state_t;
typedef struct {
    bool tft, project;
    int width, height, tiles, members;
    char id[TILES][5];
    uint8_t *vertices, *path, *markers;
    oreBook_t book;
    terrain_state_t *state;
} terrain_t;

typedef struct { char pack[32], path[260]; } catalog_item_t;
int terrain_catalog(const char *data, catalog_item_t *items, int capacity);
terrain_t *terrain_open(const char *file, const char *inner, bool tft, char *error);
void terrain_free(terrain_t *map);
bool terrain_save(terrain_t *map, const char *data, const char *name, bool replace, char *error);
bool terrain_current(const terrain_t *map, const char *data, const char *name);
bool terrain_dirty(const terrain_t *map);
const uint8_t *terrain_vertex(const terrain_t *map, int x, int y);
bool terrain_paint(terrain_t *map, int x, int y, int tool);
void terrain_end(terrain_t *map);
void terrain_edit_book(terrain_t *map, const oreBook_t *book);
bool terrain_undo(terrain_t *map);
bool terrain_redo(terrain_t *map);
#endif
