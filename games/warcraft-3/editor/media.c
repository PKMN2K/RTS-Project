/* Immutable visual payloads are shared by all snapshots of an open project.
 * Only reachable members are packed. Never serialize a host path. */
#include "media.h"
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif
#include "common/mpq.h"
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>
#include <zlib.h>
#define STBI_ONLY_PNG
#define STBI_ONLY_TGA
#define STBI_ONLY_JPEG
#define STBI_MAX_DIMENSIONS 1024 // pixels per edge for desktop icons and imported sidecars
#define STB_IMAGE_IMPLEMENTATION
#define STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS
#include "renderer/stb/stb_image.h"

enum { MEDIA_FILE=8*1024*1024, MEDIA_MAP=48*1024*1024, MEDIA_CACHE=192*1024*1024 };
enum { MDX_MAGIC=MAKEFOURCC('M','D','L','X'), MDX_VERSION=MAKEFOURCC('V','E','R','S'),
       MDX_MODEL=MAKEFOURCC('M','O','D','L'), MDX_TEXTURES=MAKEFOURCC('T','E','X','S'),
       MDX_MESH=MAKEFOURCC('G','E','O','S'), MDX_PARTICLE=MAKEFOURCC('P','R','E','2'),
       MDX_RIBBON=MAKEFOURCC('R','I','B','B'), BLP_MAGIC=MAKEFOURCC('B','L','P','1') };
typedef struct mediaBlob_s {
    struct mediaBlob_s *next;
    char file[28];
    uint8_t *data;
    uint32_t size;
} mediaBlob_t;
typedef struct { uint8_t *record; int count; } textureTable_t;
static mediaBlob_t *cache;
static uint32_t used;

static uint32_t le32(const uint8_t *p) { return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24; }

static void rollback(mediaBlob_t *mark) {
    while (cache!=mark) {
        mediaBlob_t *old=cache;
        used-=old->size;
        cache=old->next;
        free(old->data);
        free(old);
    }
}

void media_reset(void) { rollback(NULL); }

const uint8_t *media_bytes(const char *name, uint32_t *size) {
    for (mediaBlob_t *b=cache;b;b=b->next)
        if (!strcmp(name,b->file)) { *size=b->size; return b->data; }
    *size=0;
    return NULL;
}

/* Detect collisions by comparing the full payload before reusing a key. */
static bool keep(uint8_t *bytes, uint32_t size, const char *file) {
    uint32_t old;
    const uint8_t *match=media_bytes(file,&old);
    if (match) {
        bool same=old==size && !memcmp(match,bytes,size);
        free(bytes);
        return same;
    }
    mediaBlob_t *b=used+size<=MEDIA_CACHE ? malloc(sizeof(*b)) : NULL;
    if (!b) { free(bytes); return false; }
    *b=(mediaBlob_t){.next=cache,.data=bytes,.size=size};
    strcpy(b->file,file);
    cache=b;
    used+=size;
    return true;
}

static void member_key(char *name, const uint8_t *bytes, uint32_t size, bool model) {
    snprintf(name,28,ORE_PREFIX "%08x.%s",(unsigned)crc32(0,bytes,size),model ? "mdx" : "tga");
}

/* Read the top mip of classic BLP1, including its optional packed alpha plane. */
mediaPixels_t media_decode(const uint8_t *p, uint32_t n) {
    mediaPixels_t out={0};
    if (!p || n<18) return out;
    if (le32(p)!=BLP_MAGIC) {
        out.rgba=stbi_load_from_memory(p,n,&out.width,&out.height,NULL,4);
        return out;
    }
    if (n<160) return out;
    uint32_t off=le32(p+28), size=le32(p+92), w=le32(p+12), h=le32(p+16);
    if (off>n || size>n-off || !w || !h || w>1024 || h>1024) return out;
    if (!le32(p+4)) {
        uint32_t header=le32(p+156);
        if (header>n-160 || off<160+header) return out;
        uint8_t *jpg=malloc(size+header);
        if (!jpg) return out;
        memcpy(jpg,p+160,header);
        memcpy(jpg+header,p+off,size);
        out.rgba=stbi_load_from_memory(jpg,header+size,&out.width,&out.height,NULL,4);
        free(jpg);
        if (out.rgba && !le32(p+8))
            for (int i=0;i<out.width*out.height;i++) out.rgba[4*i+3]=255;
    } else if (le32(p+4)==1) {
        uint32_t bits=le32(p+8), pixels=w*h;
        if (bits!=0 && bits!=1 && bits!=4 && bits!=8) return out;
        if (off<1180 || size<pixels+(pixels*bits+7)/8) return out;
        out=(mediaPixels_t){w,h,malloc(pixels*4)};
        if (!out.rgba) return out;
        for (uint32_t i=0;i<pixels;i++) {
            const uint8_t *color=p+156+4*p[off+i];
            uint8_t *q=out.rgba+4*i;
            q[0]=color[2]; q[1]=color[1]; q[2]=color[0]; q[3]=255;
            if (bits) {
                unsigned a=p[off+pixels+i*bits/8]>>(i*bits%8), mask=(1u<<bits)-1;
                q[3]=(a&mask)*255/mask;
            }
        }
    }
    return out;
}

/* Repack imported icons and local textures in the game's native 32-bit TGA
 * path. The original PNG, TGA or BLP is never changed. */
static bool image_bytes(uint8_t **bytes, uint32_t *size) {
    mediaPixels_t img=media_decode(*bytes,*size);
    if (!img.rgba) return false;
    unsigned count=img.width*img.height;
    uint8_t *tga=calloc(1,18+4*count);
    if (!tga) { free(img.rgba); return false; }
    tga[2]=2;
    tga[12]=img.width; tga[13]=img.width>>8;
    tga[14]=img.height; tga[15]=img.height>>8;
    tga[16]=32; tga[17]=40;
    for (unsigned i=0;i<count;i++) {
        uint8_t *a=tga+18+4*i, *b=img.rgba+4*i;
        a[0]=b[2]; a[1]=b[1]; a[2]=b[0]; a[3]=b[3];
    }
    free(img.rgba);
    free(*bytes);
    *bytes=tga;
    *size=18+4*count;
    return true;
}

/* Inspect classic model chunks before reading or rewriting any fixed-width
 * texture slots. Accept only a complete outer container with visible content. */
static bool inspect(uint8_t *p, uint32_t n, textureTable_t *table) {
    if (n<16 || le32(p)!=MDX_MAGIC) return false;
    bool vers=false, model=false, draw=false;
    for (uint32_t i=4;i<n;) {
        if (n-i<8) return false;
        uint32_t tag=le32(p+i), len=le32(p+i+4);
        i+=8;
        if (len>n-i) return false;
        if (tag==MDX_VERSION) {
            if (vers || len!=4 || le32(p+i)!=800) return false;
            vers=true;
        } else if (tag==MDX_MODEL) {
            if (model || len!=372) return false;
            model=true;
        } else if (tag==MDX_TEXTURES) {
            if (table->record || len%268 || len/268>256) return false;
            table->record=p+i;
            table->count=len/268;
            for (int j=0;j<table->count;j++)
                if (!memchr(table->record+268*j+4,0,260)) return false;
        } else if (tag==MDX_MESH || tag==MDX_PARTICLE || tag==MDX_RIBBON) {
            for (uint32_t pos=0;pos<len;) {
                if (len-pos<4) return false;
                uint32_t part=le32(p+i+pos);
                if (part<80 || part>len-pos) return false;
                pos+=part;
                draw=true;
            }
        }
        i+=len;
    }
    return vers && model && draw;
}

static const char *leaf(const char *path) {
    const char *start=path;
    for (;*path;path++) if (*path=='/' || *path=='\\') start=path+1;
    return start;
}

static bool installed(const char *data, const char *name) {
    static const char *packs[]={"War3Patch.mpq","War3x.mpq","War3.mpq"};
    if (!data) return false;
    for (int i=0;i<3;i++) {
        char path[1200];
        handle_t arc, file;
        snprintf(path,sizeof(path),"%s/%s",data,packs[i]);
        if (!SFileOpenArchive(path,0,0,&arc)) continue;
        bool ok=SFileOpenFileEx(arc,name,0,&file);
        if (ok) SFileCloseFile(file);
        SFileCloseArchive(arc);
        if (ok) return true;
    }
    return false;
}

#ifdef _WIN32
bool media_browse(char *path, int capacity, bool model) {
    wchar_t file[2048]={0};
    OPENFILENAMEW dialog={0};
    dialog.lStructSize=sizeof(dialog);
    dialog.hwndOwner=GetActiveWindow();
    dialog.lpstrFilter=model ? L"Classic model (*.mdx)\0*.mdx\0" :
                               L"Command icon (*.png, *.tga, *.blp)\0*.png;*.tga;*.blp\0";
    dialog.lpstrFile=file;
    dialog.nMaxFile=sizeof(file)/sizeof(file[0]);
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&dialog) && WideCharToMultiByte(CP_UTF8,0,file,-1,path,capacity,NULL,NULL);
}
#endif

static uint8_t *disk_bytes(const char *path, uint32_t *size) {
#ifdef _WIN32
    wchar_t wide[2048];
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,2048)) return NULL;
    FILE *f=_wfopen(wide,L"rb");
#else
    FILE *f=fopen(path,"rb");
#endif
    if (!f) return NULL;
    long n=fseek(f,0,SEEK_END) ? 0 : ftell(f);
    uint8_t *bytes=n>0 && n<=MEDIA_FILE && !fseek(f,0,SEEK_SET) ? malloc(n) : NULL;
    if (bytes && fread(bytes,1,n,f)!=(size_t)n) { free(bytes); bytes=NULL; }
    fclose(f);
    if (bytes) *size=n;
    return bytes;
}

/* A model may request adjacent texture files, never an arbitrary disk path.
 * Stock paths continue to resolve through the mounted data archives. */
static bool sidecars(textureTable_t table, mediaInput_t input, char *error) {
    for (int i=0;i<table.count;i++) {
        char *ref=(char *)table.record+i*268+4;
        if (!*ref) continue;
        if (*ref=='/' || *ref=='\\' || strchr(ref,':') || strstr(ref,"..") || !*leaf(ref)) {
            strcpy(error,"Unsafe texture path in model."); return false;
        }
        if (installed(input.data,ref)) continue;
        const char *file=leaf(ref), *ext=strrchr(file,'.');
        if (!ext || (strcasecmp(ext,".blp") && strcasecmp(ext,".tga") && strcasecmp(ext,".png"))) {
            strcpy(error,"Use BLP1, PNG or TGA model textures."); return false;
        }
        char path[2048];
        int dir=leaf(input.path)-input.path;
        int len=snprintf(path,sizeof(path),"%.*s%s",dir,input.path,file);
        uint32_t size=0;
        uint8_t *bytes=len>0 && (size_t)len<sizeof(path) ? disk_bytes(path,&size) : NULL;
        if (!bytes || !image_bytes(&bytes,&size)) {
            free(bytes);
            snprintf(error,ERROR_SIZE,"Place %.45s beside the MDX and retry.",file);
            return false;
        }
        memset(ref,0,260);
        member_key(ref,bytes,size,false);
        if (!keep(bytes,size,ref)) { strcpy(error,"Texture cache full or asset conflict."); return false; }
    }
    return true;
}

bool media_import(oreMedia_t *out, mediaInput_t input, char *error) {
    bool model=input.kind!=ORE_ICON;
    const char *ext=strrchr(input.path,'.');
    if (!ext || (model ? strcasecmp(ext,".mdx") :
        strcasecmp(ext,".png") && strcasecmp(ext,".tga") && strcasecmp(ext,".blp"))) {
        strcpy(error,model ? "Choose a classic .mdx file." : "Choose a PNG, TGA or BLP1 image."); return false;
    }
    uint32_t size=0;
    uint8_t *bytes=disk_bytes(input.path,&size);
    if (!bytes) { strcpy(error,"Cannot read file. Maximum size is 8 MiB."); return false; }
    mediaBlob_t *mark=cache;
    textureTable_t table={0};
    oreMedia_t item={0};
    if (model) {
        strcpy(error,"Choose a complete classic MDX model (version 800).");
        if (!inspect(bytes,size,&table) || !sidecars(table,input,error)) goto bad;
    } else if (!image_bytes(&bytes,&size)) {
        strcpy(error,"Invalid image. Use up to 1024 x 1024 pixels."); goto bad;
    }
    snprintf(item.name,sizeof(item.name),"%.31s",leaf(input.path));
    for (char *p=item.name;*p;p++) if (*p<32 || *p>126) *p='_';
    member_key(item.file,bytes,size,model);
    if (!keep(bytes,size,item.file)) {
        bytes=NULL;
        strcpy(error,"Visual cache full or asset conflict.");
        goto bad;
    }
    *out=item;
    *error=0;
    return true;
bad:
    free(bytes);
    rollback(mark);
    return false;
}

static bool listed(const mediaList_t *list, const char *path) {
    for (int i=0;i<list->count;i++) if (!strcmp(list->file[i],path)) return true;
    return false;
}

static bool append(mediaList_t *list, const char *file) {
    if (!*file || listed(list,file)) return true;
    if (list->count==MEDIA_MAX) return false;
    strcpy(list->file[list->count++],file);
    return true;
}

/* Validate even a cached asset against the actual archive being opened. */
static bool restore(void *arc, const char *path, bool model) {
    handle_t f;
    if (!SFileOpenFileEx(arc,path,0,&f)) return false;
    uint32_t n=SFileGetFileSize(f,NULL), got=0;
    uint8_t *bytes=n && n<=MEDIA_FILE ? malloc(n) : NULL;
    bool ok=bytes && SFileReadFile(f,bytes,n,&got,NULL) && got==n;
    SFileCloseFile(f);
    if (ok) {
        char key[28];
        member_key(key,bytes,n,model);
        ok=!strcmp(path,key);
        if (!model) {
            uint32_t w=n>=18 ? bytes[12]+256*bytes[13] : 0, h=n>=18 ? bytes[14]+256*bytes[15] : 0;
            ok=ok && w && h && w<=1024 && h<=1024 && n==18+w*h*4 && bytes[2]==2 && bytes[16]==32;
        }
    }
    if (ok) return keep(bytes,n,path);
    free(bytes);
    return false;
}

/* Walk the twelve root references and each embedded texture once. Member order
 * is deterministic so the native document can still reject foreign additions. */
static bool collect(mediaList_t *list, const oreBook_t *book, void *source) {
    *list=(mediaList_t){0};
    if (!ore_modular(book)) return true;
    for (int i=0;i<ORE_SLOTS;i++)
        for (int k=0;k<ORE_MEDIA;k++)
            if (!ore_media_valid(&book->media[i][k],k) || !append(list,book->media[i][k].file)) return false;
    unsigned total=0;
    for (int i=0;i<list->count;i++) {
        const char *path=list->file[i];
        bool model=ore_filename(path,true);
        if (source && !restore(source,path,model)) return false;
        uint32_t size;
        const uint8_t *bytes=media_bytes(path,&size);
        if (!bytes || (total+=size)>MEDIA_MAP) return false;
        if (!model) continue;
        textureTable_t table={0};
        if (!inspect((uint8_t *)bytes,size,&table)) return false;
        for (int j=0;j<table.count;j++) {
            const char *tex=(const char *)table.record+268*j+4;
            if (*tex=='/' || *tex=='\\' || strchr(tex,':') || strstr(tex,"..")) return false;
            if (strncmp(tex,ORE_PREFIX,sizeof(ORE_PREFIX)-1)) continue;
            if (!ore_filename(tex,false) || !append(list,tex)) return false;
        }
    }
    return true;
}

/* Include sidecars in the map budget before committing a replacement. */
bool media_assign(oreBook_t *book, int slot, mediaInput_t input, char *error) {
    mediaBlob_t *mark=cache;
    int id=input.kind==ORE_ICON ? slot : book->node[slot].ref[ORE_VISUAL];
    oreMedia_t *out=&book->media[id][input.kind], previous=*out;
    if (!media_import(out,input,error)) return false;
    mediaList_t list;
    if (collect(&list,book,NULL)) return true;
    *out=previous;
    rollback(mark);
    strcpy(error,"Map art exceeds 48 MiB or 128 files.");
    return false;
}

bool media_write(void *archive, const oreBook_t *book, int available) {
    mediaList_t list;
    if (!collect(&list,book,NULL) || list.count>available) return false;
    for (int i=0;i<list.count;i++) {
        uint32_t size;
        const uint8_t *bytes=media_bytes(list.file[i],&size);
        if (!SFileAddFileFromBuffer(archive,list.file[i],bytes,size)) return false;
    }
    return true;
}

bool media_read(void *archive, const oreBook_t *book, mediaList_t *list) {
    mediaBlob_t *mark=cache;
    if (collect(list,book,archive)) return true;
    rollback(mark);
    return false;
}

/* Only after replacing the project, when all its undo snapshots are gone. */
void media_retain(const oreBook_t *book) {
    mediaList_t list;
    if (!collect(&list,book,NULL)) return;
    mediaBlob_t **it=&cache;
    while (*it) {
        mediaBlob_t *b=*it;
        if (listed(&list,b->file)) { it=&b->next; continue; }
        *it=b->next;
        used-=b->size;
        free(b->data);
        free(b);
    }
}
