/* Exercise the authoring document and native archive round trip without a display. */
#include "games/warcraft-3/editor/editor.h"
#include "common/mpq.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Check the public game members independently of the editor document. */
static void check_native(const char *dir, bool tft) {
    char path[1024], script[4096] = {0};
    unsigned char grid[16 + SIDE*SIDE*16], info[4];
    handle_t arc, file;
    uint32_t got;
    snprintf(path, sizeof(path), "%s/Maps/Editor/River.%s", dir, tft ? "w3x" : "w3m");
    assert(SFileOpenArchive(path, 0, 0, &arc));
    assert(SFileOpenFileEx(arc, "war3map.w3i", 0, &file));
    assert(SFileReadFile(file, info, 4, &got, NULL) && got == 4);
    assert(info[0] == (tft ? 25 : 18) && !info[1] && !info[2] && !info[3]);
    SFileCloseFile(file);
    assert(SFileOpenFileEx(arc, "war3map.wpm", 0, &file));
    assert(SFileReadFile(file, grid, sizeof(grid), &got, NULL) && got == sizeof(grid));
    assert(!memcmp(grid,"MP3W",4));
    assert(grid[16 + (24*SIDE*16 + 24*4)] == 10); /* river */
    assert(grid[16 + (15*SIDE*16 + 24*4)] == 0);  /* ford */
    assert(grid[16 + (8*SIDE*16 + 10*4)] == 8);   /* edited rock */
    SFileCloseFile(file);
    assert(SFileOpenFileEx(arc, "war3map.j", 0, &file));
    uint32_t length = SFileGetFileSize(file, NULL);
    assert(length < sizeof(script) && SFileReadFile(file, script, length, &got, NULL) && got == length);
    assert(strstr(script, "SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)"));
    assert(strstr(script, "CreateUnit(Player(0), 'earc', -704.0, 64.0"));
    assert(strstr(script, "CreateUnit(Player(1), 'ogru'"));
    assert(strstr(script, "MeleeStartingUnits()") && strstr(script,"MeleeInitVictoryDefeat()"));
    SFileCloseFile(file);
    SFileCloseArchive(arc);
}

int main(int argc, char **argv) {
    char err[256];
    assert(argc == 2);
    for (int tft = 0; tft < 2; ++tft) {
        document_t doc = {0};
        map_t before, loaded;
        new_map(&doc, tft, true);
        before = doc.map;
        assert(!validate(&doc.map));
        assert(!paint(&doc, 0, BRUSH_WATER));
        assert(paint(&doc, 8 * SIDE + 10, BRUSH_ROCK));
        assert(paint(&doc, 8 * SIDE + 11, BRUSH_ROCK));
        end_stroke(&doc);
        assert(undo(&doc) && !memcmp(&doc.map, &before, sizeof(before)));
        assert(!undo(&doc) && redo(&doc));
        assert(doc.map.ground[8 * SIDE + 11] == BRUSH_ROCK);
        int start = find_start(&doc.map, 0);
        assert(start >= 0 && paint(&doc, start, BRUSH_ERASE));
        end_stroke(&doc);
        assert(validate(&doc.map) && undo(&doc));
        assert(!validate(&doc.map));
        assert(paint(&doc, 24 * SIDE + 18, BRUSH_FIGHTER));
        end_stroke(&doc);
        assert(!redo(&doc));
        assert(!paint(&doc, 24 * SIDE + 18, BRUSH_WATER));
        assert(!paint(&doc, -1, BRUSH_TREE) && !paint(&doc, CELLS, BRUSH_MINE));
        assert(!valid_name("../escape") && !valid_name("q;exit") && !valid_name("") && valid_name("AlderFord"));
        assert(save_map(argv[1], "River", &doc.map, NULL, err));
        assert(!save_map(argv[1], "River", &doc.map, NULL, err));
        assert(load_map(argv[1], "River", tft, &loaded, err));
        assert(!memcmp(&loaded, &doc.map, sizeof(loaded)));
        doc.map.race[0] = 3;
        assert(save_map(argv[1], "River", &doc.map, &loaded, err));
        assert(!save_map(argv[1], "River", &doc.map, &loaded, err));
        assert(load_map(argv[1], "River", tft, &loaded, err) && loaded.race[0] == 3);
        check_native(argv[1], tft);
        new_map(&doc, tft, false);
        doc.player = 1;
        int old = find_start(&doc.map, 1);
        assert(paint(&doc, 30 * SIDE + 34, BRUSH_START));
        assert(!doc.map.object[old] && find_start(&doc.map, 1) == 30 * SIDE + 34);
        assert(undo(&doc) && find_start(&doc.map, 1) == old);
        cycle_race(&doc);
        assert(doc.map.race[1] == 2 && undo(&doc) && doc.map.race[1] == 1);
        for (int i = 0; i < HISTORY+4; ++i) cycle_race(&doc);
        for (int i = 0; i < HISTORY; ++i) assert(undo(&doc));
        assert(!undo(&doc));
        assert(!validate(&doc.map));
        for (int y = BORDER; y < SIDE - BORDER; y++)
            paint(&doc, y * SIDE + 24, BRUSH_WATER);
        assert(validate(&doc.map));
        assert(!save_map(argv[1], "River", &doc.map, &loaded, err));
        assert(load_map(argv[1], "River", tft, &loaded, err) && loaded.race[0] == 3);
    }
    puts("Editor document, terrain, placements, history, connectivity and archive checks passed.");
}
