#ifndef WC3_EDITOR_MEDIA_H
#define WC3_EDITOR_MEDIA_H
#include "editor.h"

/* Archive names of the unique visuals and sidecar textures in this map. */
enum { MEDIA_MAX=128 };
typedef struct { char file[MEDIA_MAX][28]; int count; } mediaList_t;
typedef struct { const char *path; int kind; const char *data; } mediaInput_t;
typedef struct { int width, height; uint8_t *rgba; } mediaPixels_t;
bool media_import(oreMedia_t *out, mediaInput_t input, char *error);
const uint8_t *media_bytes(const char *name, uint32_t *size);
mediaPixels_t media_decode(const uint8_t *data, uint32_t size);
#ifdef _WIN32
bool media_browse(char *path, int capacity, bool model);
#endif
bool media_assign(oreBook_t *book, int slot, mediaInput_t input, char *error);
bool media_write(void *archive, const oreBook_t *book, int available);
bool media_read(void *archive, const oreBook_t *book, mediaList_t *list);
void media_reset(void);
void media_retain(const oreBook_t *book);
#endif
