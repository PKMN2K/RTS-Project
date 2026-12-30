#include "editor.h"
#include <stdlib.h>
#include <string.h>

static bool playable(int c) {
    return c >= BORDER * SIDE && c < CELLS - BORDER * SIDE &&
           c % SIDE >= BORDER && c % SIDE < SIDE - BORDER;
}

int find_start(const map_t *map, int player) {
    for (int i = 0; i < CELLS; i++)
        if (map->object[i] == BRUSH_START + player * OWNER)
            return i;
    return -1;
}

static void begin_stroke(document_t *doc) {
    if (doc->stroke) return;
    if (doc->cursor == HISTORY) {
        memmove(doc->history, doc->history + 1, (HISTORY - 1) * sizeof(map_t));
        doc->cursor--;
    }
    doc->history[doc->cursor++] = doc->map;
    doc->count = doc->cursor;
    doc->stroke = true;
}

void end_stroke(document_t *doc) {
    doc->stroke = false;
}

static void exchange(document_t *doc, int i) {
    map_t was = doc->map;
    doc->map = doc->history[i];
    doc->history[i] = was;
}

bool undo(document_t *doc) {
    end_stroke(doc);
    if (!doc->cursor) return false;
    exchange(doc, --doc->cursor);
    return true;
}

bool redo(document_t *doc) {
    end_stroke(doc);
    if (doc->cursor == doc->count) return false;
    exchange(doc, doc->cursor++);
    return true;
}

void edit_book(document_t *doc, const oreBook_t *book) {
    if (!memcmp(&doc->map.book,book,sizeof(*book))) return;
    end_stroke(doc);
    begin_stroke(doc);
    doc->map.book=*book;
    end_stroke(doc);
}

void cycle_race(document_t *doc) {
    end_stroke(doc);
    begin_stroke(doc);
    uint8_t *race = &doc->map.race[doc->player];
    *race = (*race + 1) % 4;
    end_stroke(doc);
}

bool paint(document_t *doc, int c, int brush) {
    map_t *map = &doc->map;
    if (!playable(c) || brush < 0 || brush > BRUSH_ERASE) return false;
    if (brush < BRUSH_START) {
        if (map->ground[c] == brush || (brush == BRUSH_WATER && map->object[c]))
            return false;
        begin_stroke(doc);
        map->ground[c] = brush;
    } else {
        int value = brush == BRUSH_ERASE ? 0 : brush;
        if (value && (map->ground[c] == BRUSH_WATER || map->object[c])) return false;
        if (!value && !map->object[c]) return false;
        begin_stroke(doc);
        if (value == BRUSH_START) {
            int old = find_start(map, doc->player);
            if (old >= 0) map->object[old] = 0;
        }
        if (value == BRUSH_START || value >= BRUSH_WORKER) value += doc->player * OWNER;
        map->object[c] = value;
    }
    return true;
}

void new_map(document_t *doc, bool tft, bool sample) {
    memset(doc, 0, sizeof(*doc));
    map_t *map = &doc->map;
    map->tft = tft;
    map->race[1] = 1;
    if (sample) {
        for (int y = 0; y < SIDE; y++) {
            int mid = 23 + abs(y % 20 - 10) / 2 - 2;
            for (int x = 0; x < SIDE; x++) {
                int c = y * SIDE + x;
                int noise = (x * 71 + y * 43 + x * y * 17) % 37;
                if (noise < 5) map->ground[c] = BRUSH_PATH;
                bool crossing = abs(y - 15) < 2 || abs(y - 32) < 2;
                if (abs(x - mid) <= 2 && !crossing) {
                    map->ground[c] = BRUSH_WATER;
                } else if ((crossing && x > 9 && x < 39) ||
                           (abs(2 * y - 2 * x) < 4 && y > 15 && y < 32 && abs(x-mid) > 3)) {
                    map->ground[c] = noise < 7 ? BRUSH_ROUGH : BRUSH_DIRT;
                } else if (abs(x - mid) == 3) {
                    map->ground[c] = BRUSH_ROCK;
                } else if (playable(c) && noise > 6 &&
                           (y < 8 || y > 39 || x < 6 || x > 41 ||
                            (x - 12)*(x - 12) + (y - 30)*(y - 30) < 19 ||
                            (x - 35)*(x - 35) + (y - 17)*(y - 17) < 19)) {
                    map->object[c] = BRUSH_TREE;
                }
            }
        }
    }
    for (int i = 0; i < 2; i++) {
        int dir = i ? -1 : 1;
        int c = i ? CELLS - 1 - (13 * SIDE + 10) : 13 * SIDE + 10;
        map->object[c] = BRUSH_START + i * OWNER;
        map->object[c + dir * 6] = BRUSH_MINE;
        if (sample) {
            map->object[c + dir * (4 * SIDE + 4)] = BRUSH_FIGHTER + i * OWNER;
            map->object[c + dir * (4 * SIDE + 3)] = BRUSH_RANGED + i * OWNER;
        }
    }
}

/* Cheap topology check for test play. The game resolves actual unit footprints. */
const char *validate(const map_t *map) {
    const char *issue=ore_validate(&map->book);
    if (issue) return issue;
    int starts[2] = {0}, queue[CELLS], head = 0, tail = 0;
    bool seen[CELLS] = {false};
    const int delta[] = {1, -1, SIDE, -SIDE};
    if (map->tft > 1 || map->race[0] >= 4 || map->race[1] >= 4)
        return "Invalid edition or race.";
    for (int c = 0; c < CELLS; c++) {
        int kind = map->object[c] % OWNER, owner = map->object[c] / OWNER;
        if (map->ground[c] > BRUSH_WATER) return "Invalid ground.";
        if (!map->object[c]) continue;
        if (!playable(c) || kind < BRUSH_START || kind >= BRUSH_ERASE || owner > 1 ||
            ((kind == BRUSH_MINE || kind == BRUSH_TREE) && owner) || map->ground[c] == BRUSH_WATER)
            return "Invalid object placement.";
        if (kind == BRUSH_START) starts[owner]++;
    }
    if (starts[0] != 1 || starts[1] != 1) return "Place one start for each player.";
    int a = find_start(map, 0), b = find_start(map, 1);
    seen[a] = true;
    queue[tail++] = a;
    while (head < tail) {
        int c = queue[head++];
        for (int i = 0; i < 4; i++) {
            int n = c + delta[i], kind = map->object[n] % OWNER;
            if (!playable(n) || seen[n] || map->ground[n] == BRUSH_WATER ||
                kind == BRUSH_TREE || kind == BRUSH_MINE || kind == BRUSH_BARRACKS)
                continue;
            seen[n] = true;
            queue[tail++] = n;
        }
    }
    if (!seen[b]) return "Open a land route between the two starts.";
    return NULL;
}

bool valid_name(const char *name) {
    return *name && strlen(name) < NAME_SIZE &&
        strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == strlen(name);
}
