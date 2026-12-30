#ifndef SC15_PROJECT_H
#define SC15_PROJECT_H
#include <stdbool.h>
#include <stddef.h>

#define PROJECT_FILE "StarCraft-1.5.sc15"
#define PROJECT_PATH 256 // bytes including NUL, matches the engine's PATHSTR
#define PROJECT_TITLE "StarCraft 1.5"

/* Categories are the four runtime roots under Project. Authoring sources stay out of the index. */
enum { PR_ASSETS, PR_DATA, PR_MAPS, PR_SCRIPTS, PR_COUNT };
extern const char *const project_dirs[PR_COUNT];

/* Paths retain disk spelling. Sorted records and their strings belong to the current project snapshot. */
typedef struct {
    char *path;
    long long bytes;
    int group;
} projectItem_t;

/* Shared editor and game manifest, validated before replacing the last good index. */
typedef struct {
    char root[PROJECT_PATH], entry[36];
    projectItem_t *items;
    size_t count, capacity, totals[PR_COUNT];
} project_t;

extern project_t project;
extern char project_error[256];
bool project_refresh(void);
const projectItem_t *project_find(const char *id);
int project_start(int argc, const char *const *argv);
const char *project_data(void);
bool project_archive(const char *root, const char *id);
#endif
