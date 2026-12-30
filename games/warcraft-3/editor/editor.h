#ifndef WC3_EDITOR_H
#define WC3_EDITOR_H
#include <stdbool.h>
#include <stdint.h>
#include "../common/editor_spells.h"

#define SIDE 48                 /* Terrain cells on each axis. */
#define BORDER 4                /* Camera margin in cells. */
#define CELLS (SIDE * SIDE)
#define HISTORY 64              /* Whole strokes, including drags. */
#define OWNER 32                /* Player bit in an object byte. */
#define NAME_SIZE 32            /* Console-safe filename stem, including NUL. */
#define ERROR_SIZE 256

enum {
    BRUSH_GRASS, BRUSH_DIRT, BRUSH_PATH, BRUSH_ROUGH, BRUSH_ROCK, BRUSH_WATER,
    BRUSH_START, BRUSH_MINE, BRUSH_TREE, BRUSH_WORKER, BRUSH_FIGHTER,
    BRUSH_RANGED, BRUSH_BARRACKS, BRUSH_ERASE
};
typedef struct {
    uint8_t tft, race[2], ground[CELLS], object[CELLS];
    oreBook_t book;
} map_t;
typedef struct {
    map_t map, history[HISTORY];
    int player, cursor, count;
    bool stroke;
} document_t;

void new_map(document_t *doc, bool tft, bool sample);
bool paint(document_t *doc, int cell, int brush);
void edit_book(document_t *doc, const oreBook_t *book);
void cycle_race(document_t *doc);
void end_stroke(document_t *doc);
bool undo(document_t *doc);
bool redo(document_t *doc);
int find_start(const map_t *map, int player);
const char *validate(const map_t *map);
bool valid_name(const char *name);
bool load_map(const char *dir, const char *name, bool tft, map_t *out, char *error);
bool save_map(const char *dir, const char *name, const map_t *map, const map_t *previous, char *error);
#endif
