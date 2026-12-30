/* Keep the authoring state and the playable native map in one MPQ. */
#include "editor.h"
#include "media.h"
#include <stddef.h>
#include "common/mpq.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define create_dir(p) _mkdir(p)
#else
#include <unistd.h>
#define create_dir(p) mkdir(p, 0755)
#endif

#define BUFFER_SIZE (CELLS * 160) /* Largest possible member, including JASS. */
#define PATH_SIZE 1024
#define DOCUMENT "openrealm.editor"
#define VERSION "ORE1"
#define TILE 128                  /* World units per terrain cell. */

typedef struct {
    handle_t arc;
    bool reading, failed;
    size_t size;
    uint8_t bytes[BUFFER_SIZE];
} stream_t;

static void raw(stream_t *s, const void *bytes, size_t n) {
    if (n > sizeof(s->bytes) - s->size) {
        s->failed = true;
        return;
    }
    memcpy(s->bytes + s->size, bytes, n);
    s->size += n;
}

static void write_byte(stream_t *s, uint8_t n) { raw(s, &n, 1); }
static void word(stream_t *s, uint16_t n) { write_byte(s, n); write_byte(s, n >> 8); }
static void number(stream_t *s, uint32_t n) { word(s, n); word(s, n >> 16); }
static void real32(stream_t *s, float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof(bits));
    number(s, bits);
}
static void stringz(stream_t *s, const char *str) { raw(s, str, strlen(str)+1); }
static void line(stream_t *s, const char *fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n < 0 || n >= sizeof(buf)) s->failed = true;
    else raw(s, buf, n);
}

static bool read_exact(handle_t arc, const char *name, void *buf, uint32_t size) {
    handle_t file;
    uint32_t got;
    if (!SFileOpenFileEx(arc, name, 0, &file)) return false;
    bool ok = SFileGetFileSize(file, NULL) == size &&
              SFileReadFile(file, buf, size, &got, NULL) && got == size;
    SFileCloseFile(file);
    return ok;
}

static void member(stream_t *s, const char *path) {
    if (s->failed) return;
    if (s->reading) {
        void *buf = malloc(s->size);
        s->failed = !buf || !read_exact(s->arc, path, buf, s->size) || memcmp(s->bytes, buf, s->size);
        free(buf);
    } else {
        s->failed = !SFileAddFileFromBuffer(s->arc, path, s->bytes, s->size);
    }
    s->size = 0;
}

static int world(int tile) { return (tile - SIDE/2) * TILE + TILE/2; }
static int east(int c) { return world(c % SIDE); }
static int north(int c) { return world(c / SIDE); }

static void write_info(stream_t *s, const char *name, const map_t *m) {
    int half = (SIDE/2 - BORDER) * TILE;
    number(s, m->tft ? 25 : 18); number(s, 1); number(s, 6060);
    stringz(s, name); stringz(s, "OpenRealm"); stringz(s, "Two-player melee"); stringz(s, "2");
    for (int i = 0; i < 4; i++) {
        real32(s, i < 2 ? -half : half);
        real32(s, i == 0 || i == 3 ? -half : half);
    }
    for (int i = 0; i < 4; i++) number(s, BORDER);
    number(s, SIDE - BORDER*2); number(s, SIDE - BORDER*2);
    number(s, 0x60); write_byte(s, 'L'); number(s, -1);
    for (int i = 0; i < 10 + 2 * m->tft; i++) write_byte(s, 0);
    if (m->tft) {
        for (int i = 0; i < 6; i++) number(s, 0);
        write_byte(s, 0); write_byte(s, 'L'); number(s, -1);
    }
    number(s, 2);
    for (int i = 0; i < 2; i++) {
        int c = find_start(m, i);
        number(s, i); number(s, i+1); number(s, m->race[i]+1); number(s, 1);
        stringz(s, i ? "Computer" : "Player");
        real32(s, east(c)); real32(s, north(c)); number(s, 0); number(s, 0);
    }
    number(s, 2);
    for (int i = 0; i < 2; i++) {
        number(s, 0); number(s, 1 << i); stringz(s, i ? "Team 2" : "Team 1");
    }
    for (int i = 0; i < 4; i++) number(s, 0);
    member(s, "war3map.w3i");
}

static void write_terrain(stream_t *s, const map_t *m) {
    const uint8_t texture[] = {4, 0, 2, 1, 3, 0};
    raw(s, "W3E!", 4); number(s, 11); write_byte(s, 'L'); number(s, 0);
    number(s, 5); raw(s, "LdrtLdroLdrgLrokLgrs", 20);
    number(s, 2); raw(s, "CLdiCLgr", 8);
    number(s, SIDE+1); number(s, SIDE+1);
    real32(s, -SIDE*TILE/2); real32(s, -SIDE*TILE/2);
    for (int y = 0; y <= SIDE; y++) {
        for (int x = 0; x <= SIDE; x++) {
            int tile = m->ground[(y == SIDE ? y-1 : y)*SIDE + (x == SIDE ? x-1 : x)];
            bool wet = tile == BRUSH_WATER;
            for (int j = y-1; j <= y && j < SIDE; j++)
                for (int i = x-1; i <= x && i < SIDE; i++)
                    if (i >= 0 && j >= 0 && m->ground[j*SIDE+i] == BRUSH_WATER) wet = true;
            word(s, wet ? 7680 : 8192); word(s, 8448);
            write_byte(s, wet ? 0x40 : texture[tile]); write_byte(s, 0); write_byte(s, 2);
        }
    }
    member(s, "war3map.w3e");
    raw(s, "MP3W", 4); number(s, 0); number(s, SIDE*4); number(s, SIDE*4);
    for (int y = 0; y < SIDE*4; y++) {
        for (int x = 0; x < SIDE*4; x++) {
            int tile = m->ground[y/4*SIDE+x/4];
            bool edge = x/4 < BORDER || x/4 >= SIDE-BORDER || y/4 < BORDER || y/4 >= SIDE-BORDER;
            write_byte(s, edge || tile == BRUSH_WATER ? 0x0a : tile == BRUSH_ROCK ? 8 : 0);
        }
    }
    member(s, "war3map.wpm");
}

static const char *unit_id(const map_t *m, int c) {
    static const char *ids[][4] = {
        {"hpea","hfoo","hrif","hbar"}, {"opeo","ogru","ohun","obar"},
        {"uaco","ugho","ucry","usep"}, {"ewsp","earc","esen","eaom"}
    };
    int type = m->object[c] % OWNER;
    if (type == BRUSH_START) return "sloc";
    if (type == BRUSH_TREE) return "LTlt";
    if (type == BRUSH_MINE) return "ngol";
    return ids[m->race[m->object[c]/OWNER]][type-BRUSH_WORKER];
}

static void write_objects(stream_t *s, const map_t *m, bool trees) {
    int count = 0, index = 0;
    for (int c = 0; c < CELLS; c++)
        if (m->object[c] && (m->object[c] == BRUSH_TREE) == trees) count++;
    raw(s, "W3do", 4); number(s, 8); number(s, 11); number(s, count);
    for (int c = 0; c < CELLS; c++) {
        int obj = m->object[c];
        if (!obj || (obj == BRUSH_TREE) != trees) continue;
        raw(s, unit_id(m, c), 4); number(s, 0);
        real32(s, east(c)); real32(s, north(c)); real32(s, 0); real32(s, 4.712389f);
        real32(s, 1); real32(s, 1); real32(s, 1); write_byte(s, 2);
        if (trees) {
            write_byte(s, 100); number(s, -1); number(s, 0);
        } else {
            number(s, obj == BRUSH_MINE ? 15 : obj/OWNER); word(s, 0);
            number(s, -1); number(s, -1); number(s, -1); number(s, 0);
            number(s, 12500); real32(s, -1);
            number(s, 1); number(s, 0); number(s, 0); number(s, 0);
            number(s, 0); number(s, 0); number(s, -1); number(s, -1); number(s, -1);
        }
        number(s, index++);
    }
    if (trees) { number(s, 0); number(s, 0); }
    member(s, trees ? "war3map.doo" : "war3mapUnits.doo");
}

static void write_script(stream_t *s, const map_t *m) {
    const char *race[] = {"HUMAN", "ORC", "UNDEAD", "NIGHTELF"};
    line(s, "function config takes nothing returns nothing\ncall SetPlayers(2)\ncall SetTeams(2)\n");
    for (int i = 0; i < 2; i++) {
        int c = find_start(m, i);
        line(s, "call DefineStartLocation(%d, %d.0, %d.0)\n", i, east(c), north(c));
        line(s, "call SetPlayerStartLocation(Player(%d), %d)\n", i, i);
        line(s, "call SetPlayerController(Player(%d), MAP_CONTROL_%s)\n", i, i ? "COMPUTER" : "USER");
        line(s, "call SetPlayerRacePreference(Player(%d), RACE_PREF_%s)\n", i, race[m->race[i]]);
        line(s, "call SetPlayerTeam(Player(%d), %d)\n", i, i);
    }
    line(s, "endfunction\nfunction main takes nothing returns nothing\ncall InitBlizzard()\n");
    for (int c = 0; c < CELLS; c++) {
        int type = m->object[c] % OWNER;
        if (type == BRUSH_MINE)
            line(s, "call SetResourceAmount(CreateUnit(Player(15), 'ngol', %d.0, %d.0, 270.0), 12500)\n", east(c), north(c));
        else if (type >= BRUSH_WORKER)
            line(s, "call CreateUnit(Player(%d), '%s', %d.0, %d.0, 270.0)\n",
                 m->object[c]/OWNER, unit_id(m, c), east(c), north(c));
    }
    int start = find_start(m, 0);
    line(s, "call MeleeStartingResources()\ncall MeleeStartingUnits()\ncall MeleeStartingAI()\ncall MeleeInitVictoryDefeat()\n");
    line(s, "call SetCameraPosition(%d.0, %d.0)\nendfunction\n", east(start), north(start));
    member(s, "war3map.j");
}

static bool transfer(handle_t arc, const char *name, const map_t *map, bool reading) {
    stream_t *s = calloc(1, sizeof(*s));
    if (!s) return false;
    s->arc = arc;
    s->reading = reading;
    raw(s, VERSION, 4); raw(s, map, offsetof(map_t,book)); member(s, DOCUMENT);
    write_info(s, name, map);
    write_terrain(s, map);
    write_objects(s, map, true);
    write_objects(s, map, false);
    write_script(s, map);
    if (ore_present(&map->book)) {
        raw(s,&map->book,ore_size(&map->book));
        member(s,ORE_MEMBER);
        if (!reading && !media_write(arc,&map->book,MEDIA_MAX)) s->failed=true;
    }
    bool ok = !s->failed;
    free(s);
    return ok;
}

static bool read_archive(const char *path, const char *name, bool tft, map_t *out) {
    handle_t arc;
    struct { char tag[4]; map_t map; } data={0};
    if (!SFileOpenArchive(path, 0, 0, &arc)) return false;
    /* Reject maps augmented by other tools instead of dropping imported members on save. */
    static const char expected[] =
        DOCUMENT "\nwar3map.w3i\nwar3map.w3e\nwar3map.wpm\nwar3map.doo\n"
        "war3mapUnits.doo\nwar3map.j\n(listfile)\n";
    char members[256+MEDIA_MAX*30];
    bool classic=read_exact(arc,"(listfile)",members,sizeof(expected)-1) &&
                 !memcmp(members,expected,sizeof(expected)-1);
    bool spells=false;
    uint8_t bytes[sizeof(oreBook_t)];
    const uint32_t sizes[]={sizeof(bytes),ORE_V2_SIZE,ORE_V1_SIZE};
    for (int i=0;!classic && i<3;i++) {
        if (!read_exact(arc,ORE_MEMBER,bytes,sizes[i])) continue;
        mediaList_t list;
        oreBook_t *book=&data.map.book;
        if (!ore_decode(book,bytes,sizes[i]) || ore_validate(book) || !media_read(arc,book,&list)) break;
        char wanted[sizeof(members)];
        size_t len=sizeof(expected)-sizeof("(listfile)\n");
        memcpy(wanted,expected,len);
        len+=sprintf(wanted+len,ORE_MEMBER "\n");
        for (int k=0;k<list.count;k++) len+=sprintf(wanted+len,"%s\n",list.file[k]);
        len+=sprintf(wanted+len,"(listfile)\n");
        spells=read_exact(arc,"(listfile)",members,len) && !memcmp(members,wanted,len);
        break;
    }
    bool ok = (classic || spells) &&
        read_exact(arc, DOCUMENT, &data, 4+offsetof(map_t,book)) &&
        !memcmp(data.tag, VERSION, 4) && data.map.tft == tft &&
        !validate(&data.map) && transfer(arc, name, &data.map, true);
    SFileCloseArchive(arc);
    if (ok) *out = data.map;
    return ok;
}

static bool map_path(char *path, const char *dir, const char *name, bool tft) {
    return valid_name(name) && snprintf(path, PATH_SIZE, "%s/Maps/Editor/%s.%s",
        dir, name, tft ? "w3x" : "w3m") < PATH_SIZE;
}

bool load_map(const char *dir, const char *name, bool tft, map_t *out, char *error) {
    char path[PATH_SIZE];
    if (!map_path(path, dir, name, tft) || !read_archive(path, name, tft, out)) {
        strcpy(error, "Map missing, modified externally or not an editor project.");
        return false;
    }
    return true;
}

bool save_map(const char *dir, const char *name, const map_t *map, const map_t *previous, char *error) {
    char path[PATH_SIZE], tmp[PATH_SIZE+8], folder[PATH_SIZE];
    const char *issue = validate(map);
    handle_t arc;
    map_t check;
    if (issue || !map_path(path, dir, name, map->tft)) {
        strcpy(error, issue ? issue : "Invalid name or data path.");
        return false;
    }
    strcpy(folder, path);
    *strrchr(folder, '/') = 0;
    char *slash = strrchr(folder, '/');
    *slash = 0;
    strcpy(error, "Cannot create Maps/Editor in the data folder.");
    if (create_dir(folder) && errno != EEXIST) return false;
    *slash = '/';
    if (create_dir(folder) && errno != EEXIST) return false;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *lock = fopen(tmp, "wbx");
    if (!lock) {
        strcpy(error, "Temporary file busy or data folder read-only.");
        return false;
    }
    fclose(lock);
    bool ok = false;
    strcpy(error, "Could not write and verify map archive.");
    if (SFileCreateArchive(tmp, 0, 16+MEDIA_MAX, &arc)) {
        ok = transfer(arc, name, map, false);
        ok = SFileCloseArchive(arc) && ok && read_archive(tmp, name, map->tft, &check) &&
             !memcmp(&check, map, sizeof(check));
    }
    if (ok && previous && (!read_archive(path, name, map->tft, &check) ||
                           memcmp(previous, &check, sizeof(check)))) {
        strcpy(error, "File changed on disk. Use Save As.");
        ok = false;
    }
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(tmp, path, previous ? MOVEFILE_REPLACE_EXISTING : 0);
#else
        ok = previous ? !rename(tmp, path) : !link(tmp, path);
#endif
        if (!ok) strcpy(error, "Cannot replace this file. Use a different name.");
    }
    remove(tmp);
    return ok;
}
