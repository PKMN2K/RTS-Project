/* Native terrain projects retain all scenario payloads, including unknown imports.
 * Only grid cells explicitly painted by the author are changed. */
#include "terrain.h"
#include "media.h"
#include "common/mpq.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define make_dir(p) _mkdir(p)
#else
#include <unistd.h>
#define make_dir(p) mkdir(p,0755)
#endif

#define TERRAIN "war3map.w3e"
#define PATHING "war3map.wpm"
#define PROJECT "openrealm.terrain"
#define MAX_MAP_BYTES (96u*1024*1024) /* Compressed archive or single payload. */
#define MAX_MEMBERS 4096              /* Account for every occupied block. */
#define MAX_CELLS 480                 /* Per axis, excluding the last vertex. */
#define HISTORY_BYTES (32u*1024*1024) /* Limit large-map undo memory. */

typedef struct { uint32_t size; uint8_t *bytes; } buffer_t;
typedef struct { int index; uint8_t vertex[7], path[16]; } edit_t;
typedef struct {
    int count, capacity;
    edit_t *edits;
    bool spell_edit;
    oreBook_t book;
} stroke_t;
struct terrain_state_s {
    buffer_t source, land, path, names;
    char *member[MAX_MEMBERS];
    oreBook_t saved_book;
    int saved, cursor, count;
    uint8_t *visited;
    stroke_t stack[HISTORY], pending;
};

static uint32_t u32(const uint8_t *b) {
    return b[0] | b[1]<<8 | b[2]<<16 | (uint32_t)b[3]<<24;
}

static float f32(const uint8_t *b) {
    uint32_t bits=u32(b);
    float f;
    memcpy(&f,&bits,4);
    return f;
}

static buffer_t read_disk(const char *path) {
    buffer_t b = {0};
    FILE *f = fopen(path,"rb");
    if (!f) return b;
    if (!fseek(f,0,SEEK_END)) {
        long n = ftell(f);
        if (n>0 && n<=MAX_MAP_BYTES && !fseek(f,0,SEEK_SET)) {
            b.bytes = malloc(n);
            if (b.bytes && fread(b.bytes,1,n,f)==n) b.size=n;
            else { free(b.bytes); b.bytes=NULL; }
        }
    }
    fclose(f);
    return b;
}

static buffer_t read_member(handle_t archive, const char *name, uint32_t limit) {
    buffer_t b = {0};
    handle_t f;
    if (!SFileOpenFileEx(archive,name,0,&f)) return b;
    uint32_t n=SFileGetFileSize(f,NULL), got=0;
    if (n<=limit) {
        b.bytes=malloc(n+1);
        if (b.bytes && (!n || (SFileReadFile(f,b.bytes,n,&got,NULL) && got==n))) {
            b.size=n;
            b.bytes[n]=0;
        } else { free(b.bytes); b.bytes=NULL; }
    }
    SFileCloseFile(f);
    return b;
}

static bool has(handle_t archive, const char *name) {
    handle_t f;
    if (!SFileOpenFileEx(archive,name,0,&f)) return false;
    SFileCloseFile(f);
    return true;
}

static bool same(buffer_t a, buffer_t b) {
    return a.bytes && b.bytes && a.size==b.size && !memcmp(a.bytes,b.bytes,a.size);
}

static int by_path(const void *a, const void *b) {
    return strcasecmp(((const catalog_item_t *)a)->path,((const catalog_item_t *)b)->path);
}

int terrain_catalog(const char *data, catalog_item_t *items, int capacity) {
    const char *packs[]={"War3Patch.mpq","War3x.mpq","War3.mpq"};
    int count=0;
    for (int i=0;i<3;i++) {
        char path[1200];
        handle_t pack;
        snprintf(path,sizeof(path),"%s/%s",data,packs[i]);
        if (!SFileOpenArchive(path,0,0,&pack)) continue;
        buffer_t list=read_member(pack,"(listfile)",16*1024*1024);
        SFileCloseArchive(pack);
        if (!list.bytes) continue;
        for (char *s=strtok((char *)list.bytes,"\r\n");s && count<capacity;s=strtok(NULL,"\r\n")) {
            for (char *p=s;*p;p++) if (*p=='\\') *p='/';
            const char *dot=strrchr(s,'.');
            if (!dot || (strcasecmp(dot,".w3m") && strcasecmp(dot,".w3x")) ||
                strncasecmp(s,"maps/",5) || strlen(s)>=sizeof(items[0].path)) continue;
            int j=0;
            while (j<count && strcasecmp(items[j].path,s)) j++;
            if (j<count) continue;
            strcpy(items[count].pack,packs[i]);
            strcpy(items[count++].path,s);
        }
        free(list.bytes);
    }
    qsort(items,count,sizeof(*items),by_path);
    return count;
}

/* Only accept complete, named, classic archives. Internal MPQ bookkeeping and
 * publisher metadata belong to the source archive and are never transplanted. */
static bool index_map(terrain_t *m, handle_t arc, uint32_t blocks) {
    terrain_state_t *s=m->state;
    if (has(arc,"openrealm.editor")) return false;
    s->names=read_member(arc,"(listfile)",1024*1024);
    if (!s->names.bytes || memchr(s->names.bytes,0,s->names.size)) return false;
    int accounted=1+has(arc,"(attributes)")+has(arc,"(signature)");
    uint64_t total=0;
    for (char *n=strtok((char *)s->names.bytes,"\r\n");n;n=strtok(NULL,"\r\n")) {
        if (!strcasecmp(n,"(listfile)") || !strcasecmp(n,"(attributes)") || !strcasecmp(n,"(signature)")) continue;
        if (strlen(n)>255 || m->members>=MAX_MEMBERS-1) return false;
        for (char *p=n;*p;p++) if (*p=='\\') *p='/';
        if (*n=='/' || strstr(n,"//") || n[strlen(n)-1]=='/') return false;
        if (!strcasecmp(n,ORE_MEMBER)) {
            if (ore_present(&m->book)) return false;
            buffer_t payload=read_member(arc,n,sizeof(m->book));
            bool valid=ore_decode(&m->book,payload.bytes,payload.size);
            free(payload.bytes);
            if (!valid || ore_validate(&m->book)) return false;
            s->saved_book=m->book;
            accounted++;
            continue;
        }
        if (!strcasecmp(n,PROJECT)) {
            if (m->project) return false;
            buffer_t tag=read_member(arc,n,5);
            m->project=tag.size==5 && !memcmp(tag.bytes,"ORT1",4) && tag.bytes[4]==m->tft;
            free(tag.bytes);
            if (!m->project) return false;
            accounted++;
            continue;
        }
        for (int i=0;i<m->members;i++) if (!strcasecmp(n,s->member[i])) return false;
        handle_t f;
        if (!SFileOpenFileEx(arc,n,0,&f)) return false;
        uint32_t size=SFileGetFileSize(f,NULL);
        SFileCloseFile(f);
        total+=size;
        if (size>MAX_MAP_BYTES || total>3*MAX_MAP_BYTES) return false;
        s->member[m->members++]=n;
    }
    if (accounted+m->members!=blocks) return false;
    mediaList_t list;
    if (!media_read(arc,&m->book,&list)) return false;
    /* Remove exactly the assets owned by this book from the opaque copy set.
     * Any unrelated scenario imports must survive edits unchanged. */
    for (int i=0;i<list.count;i++) {
        for (char *p=list.file[i];*p;p++) if (*p=='\\') *p='/';
        int j=0;
        while (j<m->members && strcasecmp(list.file[i],s->member[j])) j++;
        if (j==m->members) return false;
        m->members--;
        memmove(s->member+j,s->member+j+1,(m->members-j)*sizeof(*s->member));
    }
    return true;
}

static bool parse_grids(terrain_t *m, handle_t arc) {
    terrain_state_t *s=m->state;
    s->land=read_member(arc,TERRAIN,2*1024*1024);
    s->path=read_member(arc,PATHING,4*1024*1024);
    const uint8_t *b=s->land.bytes,*p=s->path.bytes;
    if (s->land.size<41 || memcmp(b,"W3E!",4) || u32(b+4)!=11 ||
        s->path.size<16 || memcmp(p,"MP3W",4) || u32(p+4)!=0) return false;
    uint32_t tiles=u32(b+13);
    if (!tiles || tiles>TILES || s->land.size<37+4*tiles) return false;
    m->tiles=tiles;
    for (int i=0;i<m->tiles;i++) memcpy(m->id[i],b+17+i*4,4);
    uint32_t cliffs=u32(b+17+tiles*4);
    if (cliffs>256) return false; /* W3E_MAX_PALETTE_ENTRIES in the game reader. */
    uint32_t offset=21+(tiles+cliffs)*4;
    if (s->land.size<offset+16) return false;
    uint32_t w=u32(b+offset),h=u32(b+offset+4);
    if (w<2 || h<2 || w>MAX_CELLS+1 || h>MAX_CELLS+1 ||
        s->land.size!=offset+16+w*h*7 || u32(p+8)!=(w-1)*4 || u32(p+12)!=(h-1)*4 ||
        s->path.size!=16+(w-1)*(h-1)*16) return false;
    m->width=w-1; m->height=h-1;
    m->vertices=s->land.bytes+offset+16;
    m->path=s->path.bytes+16;
    m->markers=calloc(m->width*m->height,1);
    s->visited=calloc(m->width*m->height,1);
    return m->markers && s->visited;
}

/* Preview only. No placement stream is regenerated by the terrain editor. */
static bool skip(const uint8_t **p, const uint8_t *end, uint32_t count, int stride) {
    if (count>(end-*p)/stride) return false;
    *p+=count*stride;
    return true;
}
static bool skip_array(const uint8_t **p, const uint8_t *end, int stride) {
    if (end-*p<4) return false;
    uint32_t n=u32(*p);
    *p+=4;
    return skip(p,end,n,stride);
}

static void mark_positions(terrain_t *m, buffer_t b, bool units) {
    if (b.size<16 || memcmp(b.bytes,"W3do",4)) return;
    const uint8_t *p=b.bytes+16, *end=b.bytes+b.size;
    uint32_t version=u32(b.bytes+4), sub=u32(b.bytes+8), count=u32(b.bytes+12);
    if (version!=7 && version!=8) return;
    for (uint32_t i=0;i<count;i++) {
        if (end-p<38) return;
        float x=(f32(p+8)-f32(m->vertices-8))/128;
        float y=(f32(p+12)-f32(m->vertices-4))/128;
        int type=0;
        if (units) {
            type=!memcmp(p,"sloc",4) ? MARK_START : !memcmp(p,"ngol",4) ? MARK_MINE : MARK_UNIT;
        } else if (p[1]=='T' && p[0]!='\0') type=MARK_TREE;
        if (type && x>=0 && y>=0 && x<m->width && y<m->height) {
            uint8_t *at=&m->markers[(int)y*m->width+(int)x];
            if (!*at || type==MARK_START || type==MARK_MINE) *at=type;
        }
        p+=36;
        if (!skip(&p,end,1,units ? 15 : 2)) return;
        if (units || version>=8) {
            if ((units ? sub>=11 : version>=8) && !skip(&p,end,1,4)) return;
            if (end-p<4) return;
            uint32_t sets=u32(p); p+=4;
            for (uint32_t j=0;j<sets;j++) if (!skip_array(&p,end,8)) return;
        }
        if (units) {
            if (!skip(&p,end,1,sub>=11 ? 24 : 12) || !skip_array(&p,end,8) ||
                !skip_array(&p,end,12) || end-p<4) return;
            uint32_t flag=u32(p); p+=4;
            if (flag==0 && !skip(&p,end,1,4)) return;
            if (flag==1 && !skip(&p,end,1,8)) return;
            if (flag==2 && !skip_array(&p,end,8)) return;
            if (!skip(&p,end,1,8)) return;
        }
        if (!skip(&p,end,1,4)) return;
    }
}

terrain_t *terrain_open(const char *file, const char *inner, bool tft, char *error) {
    terrain_t *m=calloc(1,sizeof(*m));
    handle_t arc=NULL;
    strcpy(error,"Cannot open map or archive.");
    if (!m) return NULL;
    m->tft=tft;
    terrain_state_t *s=m->state=calloc(1,sizeof(*s));
    if (!s) goto fail;
    if (inner) {
        handle_t pack;
        if (!SFileOpenArchive(file,0,0,&pack)) goto fail;
        s->source=read_member(pack,inner,MAX_MAP_BYTES);
        SFileCloseArchive(pack);
    } else s->source=read_disk(file);
    if (!s->source.bytes) goto fail;
    strcpy(error,"Unsupported map archive or incomplete file list.");
    uint32_t prefix=s->source.size>=512 && !memcmp(s->source.bytes,"HM3W",4) ? 512 : 0;
    const uint8_t *header=s->source.bytes+prefix;
    uint32_t size=s->source.size-prefix;
    if (size<32 || memcmp(header,"MPQ\x1a",4) || u32(header+4)!=32 || header[12] || header[13] ||
        u32(header+8)>size || u32(header+16)>size || u32(header+20)>size ||
        u32(header+24)>(size-u32(header+16))/16 || u32(header+28)>(size-u32(header+20))/16 ||
        !u32(header+24) || u32(header+28)>MAX_MEMBERS ||
        !SFileOpenArchiveFromMemory(header,size,0,&arc) || !index_map(m,arc,u32(header+28))) goto fail;
    strcpy(error,"Unsupported terrain or pathing grid.");
    if (!parse_grids(m,arc)) goto fail;
    for (int units=0;units<2;units++) {
        buffer_t b=read_member(arc,units ? "war3mapUnits.doo" : "war3map.doo",16*1024*1024);
        mark_positions(m,b,units);
        free(b.bytes);
    }
    SFileCloseArchive(arc);
    s->saved=m->project ? 0 : -1;
    *error=0;
    return m;
fail:
    if (arc) SFileCloseArchive(arc);
    terrain_free(m);
    return NULL;
}

void terrain_free(terrain_t *m) {
    if (!m) return;
    terrain_state_t *s=m->state;
    if (s) {
        free(s->source.bytes); free(s->names.bytes); free(s->land.bytes); free(s->path.bytes);
        free(s->visited); free(s->pending.edits);
        for (int i=0;i<s->count;i++) free(s->stack[i].edits);
        free(s);
    }
    free(m->markers);
    free(m);
}

const uint8_t *terrain_vertex(const terrain_t *m, int x, int y) {
    return m->vertices+7*(y*(m->width+1)+x);
}

static void swap_cell(terrain_t *m, edit_t *edit, bool restore) {
    int x=edit->index%m->width, y=edit->index/m->width;
    uint8_t *v=m->vertices+7*(y*(m->width+1)+x);
    uint8_t *p=m->path+16*y*m->width+4*x;
    edit_t old={.index=edit->index};
    memcpy(old.vertex,v,7);
    for (int j=0;j<4;j++) memcpy(old.path+j*4,p+j*m->width*4,4);
    if (restore) {
        memcpy(v,edit->vertex,7);
        for (int j=0;j<4;j++) memcpy(p+j*m->width*4,edit->path+j*4,4);
    }
    *edit=old;
}

bool terrain_paint(terrain_t *m, int x, int y, int tool) {
    if (x<0 || y<0 || x>=m->width || y>=m->height || tool<0 ||
        (tool>=m->tiles && tool<TILES) || tool>T_BUILD) return false;
    terrain_state_t *s=m->state;
    int cell=y*m->width+x;
    if (s->visited[cell]) return false;
    stroke_t *stroke=&s->pending;
    if (stroke->count==stroke->capacity) {
        int cap=stroke->capacity ? stroke->capacity*2 : 64;
        edit_t *more=realloc(stroke->edits,cap*sizeof(*more));
        if (!more) return false;
        stroke->edits=more;
        stroke->capacity=cap;
    }
    edit_t *edit=stroke->edits+stroke->count;
    edit->index=cell;
    swap_cell(m,edit,false);
    uint8_t *v=m->vertices+7*(y*(m->width+1)+x);
    if (tool<TILES) {
        if ((v[4]&15)==tool) return false;
        v[4]=(v[4]&0xf0)|tool;
    } else if (tool==T_RAISE || tool==T_LOWER) {
        int height=v[0]+256*v[1]+(tool==T_RAISE ? 32 : -32);
        if (height<0 || height>65535) return false;
        v[0]=height; v[1]=height>>8;
    } else {
        int bit=tool<=T_ALLOW ? 2 : 8;
        bool changed=false;
        for (int j=0;j<4;j++) for (int i=0;i<4;i++) {
            uint8_t *p=m->path+(4*y+j)*4*m->width+4*x+i;
            uint8_t value=tool==T_BLOCK || tool==T_NO_BUILD ? *p|bit : *p&~bit;
            changed|=value!=*p;
            *p=value;
        }
        if (!changed) return false;
    }
    stroke->count++;
    s->visited[cell]=1;
    return true;
}

void terrain_end(terrain_t *m) {
    terrain_state_t *s=m->state;
    if (!s->pending.count && !s->pending.spell_edit) return;
    for (int i=0;i<s->pending.count;i++) s->visited[s->pending.edits[i].index]=0;
    while (s->count>s->cursor) free(s->stack[--s->count].edits);
    if (s->saved>s->cursor) s->saved=-1;
    size_t bytes=s->pending.capacity*sizeof(edit_t);
    for (int i=0;i<s->count;i++) bytes+=s->stack[i].capacity*sizeof(edit_t);
    while (s->count && (s->count==HISTORY || bytes>HISTORY_BYTES)) {
        bytes-=s->stack[0].capacity*sizeof(edit_t);
        free(s->stack[0].edits);
        s->count--; s->cursor--;
        if (s->saved>=0) s->saved--;
        memmove(s->stack,s->stack+1,s->count*sizeof(stroke_t));
    }
    s->stack[s->count++]=s->pending;
    s->cursor=s->count;
    s->pending=(stroke_t){0};
}

void terrain_edit_book(terrain_t *m, const oreBook_t *book) {
    if (!memcmp(&m->book,book,sizeof(*book))) return;
    terrain_end(m);
    m->state->pending.spell_edit=true;
    m->state->pending.book=m->book;
    m->book=*book;
    terrain_end(m);
}

static bool history(terrain_t *m, bool redo) {
    terrain_end(m);
    terrain_state_t *s=m->state;
    if (redo ? s->cursor==s->count : !s->cursor) return false;
    stroke_t *stroke=&s->stack[redo ? s->cursor++ : --s->cursor];
    if (stroke->spell_edit) {
        oreBook_t copy=m->book;
        m->book=stroke->book;
        stroke->book=copy;
    }
    for (int i=0;i<stroke->count;i++) swap_cell(m,&stroke->edits[i],true);
    return true;
}
bool terrain_undo(terrain_t *m) { return history(m,false); }
bool terrain_redo(terrain_t *m) { return history(m,true); }
bool terrain_dirty(const terrain_t *m) {
    return memcmp(&m->book,&m->state->saved_book,sizeof(m->book)) ||
           m->state->pending.count || m->state->cursor!=m->state->saved;
}

static bool transfer_map(const terrain_t *m, handle_t target, bool verify) {
    terrain_state_t *s=m->state;
    handle_t source;
    uint32_t offset=!memcmp(s->source.bytes,"HM3W",4) ? 512 : 0;
    if (!SFileOpenArchiveFromMemory(s->source.bytes+offset,s->source.size-offset,0,&source)) return false;
    uint8_t tag[]={'O','R','T','1',m->tft};
    bool ok=true;
    for (int i=0;ok && i<=m->members;i++) {
        const char *name=i==m->members ? PROJECT : s->member[i];
        buffer_t owned={0}, payload;
        if (!strcasecmp(name,TERRAIN)) payload=s->land;
        else if (!strcasecmp(name,PATHING)) payload=s->path;
        else if (i==m->members) payload=(buffer_t){sizeof(tag),tag};
        else payload=owned=read_member(source,name,MAX_MAP_BYTES);
        if (!payload.bytes) ok=false;
        else if (verify) {
            buffer_t written=read_member(target,name,MAX_MAP_BYTES);
            ok=same(written,payload);
            free(written.bytes);
        } else ok=SFileAddFileFromBuffer(target,name,payload.bytes,payload.size);
        free(owned.bytes);
    }
    if (ok && ore_present(&m->book)) {
        uint32_t size=ore_size(&m->book);
        if (verify) {
            buffer_t copy=read_member(target,ORE_MEMBER,size);
            mediaList_t list;
            ok=copy.size==size && !memcmp(copy.bytes,&m->book,size) && media_read(target,&m->book,&list);
            free(copy.bytes);
        } else ok=SFileAddFileFromBuffer(target,ORE_MEMBER,&m->book,size) && media_write(target,&m->book,MAX_MEMBERS-m->members-3);
    }
    SFileCloseArchive(source);
    return ok;
}

static bool project_path(const terrain_t *m, const char *data, const char *name, char *path) {
    return valid_name(name) && snprintf(path,1024,"%s/Maps/Editor/%s.%s",data,name,m->tft?"w3x":"w3m")<1024;
}

bool terrain_current(const terrain_t *m, const char *data, const char *name) {
    char path[1024];
    if (!m->project || !project_path(m,data,name,path)) return false;
    buffer_t disk=read_disk(path);
    bool ok=same(disk,m->state->source);
    free(disk.bytes);
    return ok;
}

static bool keep_prefix(const terrain_t *m, const char *path) {
    if (memcmp(m->state->source.bytes,"HM3W",4)) return true;
    buffer_t archive=read_disk(path);
    if (!archive.bytes) return false;
    FILE *out=fopen(path,"wb");
    bool ok=out && fwrite(m->state->source.bytes,1,512,out)==512 &&
            fwrite(archive.bytes,1,archive.size,out)==archive.size;
    if (out && fclose(out)) ok=false;
    free(archive.bytes);
    return ok;
}

bool terrain_save(terrain_t *m, const char *data, const char *name, bool replace, char *error) {
    char path[1024], tmp[1032], dir[1024];
    terrain_end(m);
    const char *issue=ore_validate(&m->book);
    if (issue) { strcpy(error,issue); return false; }
    strcpy(error,"Invalid map name or data path.");
    if (!project_path(m,data,name,path)) return false;
    strcpy(error,"Cannot write to Maps/Editor.");
    snprintf(dir,sizeof(dir),"%s/Maps",data);
    if (make_dir(dir) && errno!=EEXIST) return false;
    strcat(dir,"/Editor");
    if (make_dir(dir) && errno!=EEXIST) return false;
    snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE *lock=fopen(tmp,"wbx");
    if (!lock) return false;
    fclose(lock);
    bool ok=false;
    buffer_t copy={0};
    handle_t arc;
    strcpy(error,"Could not save every map file. The original is unchanged.");
    if (SFileCreateArchive(tmp,0,m->members+3+MEDIA_MAX,&arc)) {
        bool written=transfer_map(m,arc,false);
        if (SFileCloseArchive(arc) && written && keep_prefix(m,tmp)) {
            copy=read_disk(tmp);
            if (copy.bytes && SFileOpenArchiveFromMemory(copy.bytes,copy.size,0,&arc)) {
                ok=transfer_map(m,arc,true);
                SFileCloseArchive(arc);
            }
        }
    }
    if (ok && replace && !terrain_current(m,data,name)) {
        strcpy(error,"File changed on disk. Use Save As.");
        ok=false;
    }
    if (ok) {
#ifdef _WIN32
        ok=MoveFileExA(tmp,path,replace ? MOVEFILE_REPLACE_EXISTING : 0);
#else
        ok=replace ? !rename(tmp,path) : !link(tmp,path);
#endif
        if (!ok) strcpy(error,"Cannot replace that file. Use Save As with a new name.");
    }
    remove(tmp);
    if (ok) {
        free(m->state->source.bytes);
        m->state->source=copy;
        m->project=true;
        m->state->saved=m->state->cursor;
        m->state->saved_book=m->book;
        *error=0;
    } else free(copy.bytes);
    return ok;
}
