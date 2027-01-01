/* Native project index shared by the editor and standalone. No generated database on disk. */
#include "project.h"
#include "common/mpq.h"
#include <SDL2/SDL.h>
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#endif

project_t project;
char project_error[256];
const char *const project_dirs[] = {"Assets", "Data", "Maps", "Scripts"};
static char archives[PROJECT_PATH];

const char *project_data(void) { return archives; }

static bool fail(const char *fmt, ...) {
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(project_error,sizeof(project_error),fmt,ap);
    va_end(ap);
    return false;
}

/* Reject truncated paths, including the directory separator and the last component. */
static bool join(char *out, size_t size, const char *dir, const char *file) {
    int n=snprintf(out,size,"%s/%s",dir,file);
    return (n>=0 && (size_t)n<size) || fail("Path too long under %.150s",dir);
}

/* Stems are also used by the native map dialog and passed as a command-line argument. */
static bool valid_stem(const char *name) {
    const char *letters="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-";
    if (!*name || strlen(name)>31 || strspn(name,letters)!=strlen(name))
        return fail("Invalid project map name: %.100s",name);
    return true;
}

/* The entry is a simple filename. No absolute paths or arbitrary engine commands in the manifest. */
static bool manifest(project_t *p) {
    char path[PROJECT_PATH*2], line[256];
    if (!join(path,sizeof(path),p->root,PROJECT_FILE)) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return fail("Cannot open %.210s",path);
    bool version=false, valid=true;
    while (fgets(line,sizeof(line),f)) {
        line[strcspn(line,"\r\n")]=0;
        if (!*line || *line=='#') continue;
        if (!version && !strcmp(line,"format=1")) version=true;
        else if (!*p->entry && !strncmp(line,"entry=",6) && strlen(line+6)<sizeof(p->entry) && line[6])
            strcpy(p->entry,line+6);
        else { valid=false; break; }
    }
    valid=valid && !ferror(f);
    fclose(f);
    char stem[sizeof(p->entry)];
    strcpy(stem,p->entry);
    char *dot=strrchr(stem,'.');
    if (!valid || !version || !dot || (strcmp(dot,".w3x") && strcmp(dot,".w3m")))
        return fail("Invalid " PROJECT_FILE ". Expected format=1 and entry=MapName.w3x or .w3m");
    *dot=0;
    return valid_stem(stem);
}

static void release(project_t *p) {
    for (size_t i=0;i<p->count;i++) free(p->items[i].path);
    free(p->items);
    memset(p,0,sizeof(*p));
}

static void close_project(void) { release(&project); }

/* Grow only when a new file is found, so large asset trees cost no fixed allocation. */
static bool append(project_t *p, int group, const char *path, long long bytes) {
    if (p->capacity==p->count) {
        size_t cap=p->capacity ? p->capacity*2 : 32;
        if (cap>SIZE_MAX/sizeof(*p->items)) return fail("Too many project files");
        projectItem_t *items=realloc(p->items,cap*sizeof(*items));
        if (!items) return fail("Out of memory indexing project");
        p->items=items;
        p->capacity=cap;
    }
    char *copy=malloc(strlen(path)+1);
    if (!copy) return fail("Out of memory indexing project");
    p->items[p->count++]=(projectItem_t){strcpy(copy,path),bytes,group};
    p->totals[group]++;
    return true;
}

/* Never recurse through junctions or symlinks. A cycle or external work tree cannot enter the registry. */
static bool scan(project_t *p, int group, const char *rel) {
    char disk[2*PROJECT_PATH], child[PROJECT_PATH];
    struct stat st;
    if (!join(disk,sizeof(disk),p->root,rel)) return false;
#ifdef _WIN32
    DWORD attr=GetFileAttributesA(disk);
    if (attr!=INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT))
        return fail("Unsupported project link: %.200s",rel);
    if (stat(disk,&st)) return fail("Cannot inspect %.200s",rel);
#else
    if (lstat(disk,&st)) return fail("Cannot inspect %.200s",rel);
    if (S_ISLNK(st.st_mode)) return fail("Unsupported project link: %.200s",rel);
#endif
    if (S_ISREG(st.st_mode) && strchr(rel,'/')) return append(p,group,rel,st.st_size);
    if (!S_ISDIR(st.st_mode)) return fail("Expected a directory: %.200s",rel);
    DIR *d=opendir(disk);
    if (!d) return fail("Cannot read %.200s",rel);
    bool ok=true;
    while (ok) {
        errno=0;
        struct dirent *item=readdir(d);
        if (!item) {
            if (errno) ok=fail("Error reading %.200s",rel);
            break;
        }
        const char *name=item->d_name;
        size_t len=strlen(name);
        if (name[0]=='.' || (len>=4 && !strcasecmp(name+len-4,".tmp"))) continue;
        if (strpbrk(name,"\\:\r\n\t\"<>|?*")) ok=fail("Nonportable project name: %.180s",name);
        else ok=join(child,sizeof(child),rel,name) && scan(p,group,child);
    }
    closedir(d);
    return ok;
}

static int by_path(const void *a, const void *b) {
    return strcasecmp(((const projectItem_t *)a)->path,((const projectItem_t *)b)->path);
}

static const projectItem_t *lookup(const project_t *p, const char *id) {
    projectItem_t key={.path=(char *)id};
    return p->count ? bsearch(&key,p->items,p->count,sizeof(key),by_path) : NULL;
}

const projectItem_t *project_find(const char *id) { return lookup(&project,id); }

/* Maps must have native map metadata and terrain. A renamed or truncated file is not a startup map. */
bool project_archive(const char *root, const char *id) {
    char file[2*PROJECT_PATH];
    const char *members[]={"war3map.w3i","war3map.w3e"};
    if (!join(file,sizeof(file),root,id)) return false;
    handle_t arc;
    if (!SFileOpenArchive(file,0,0,&arc)) return fail("Invalid map archive: %.180s",id);
    bool ok=true;
    for (int i=0;i<2 && ok;i++) {
        handle_t part;
        ok=SFileOpenFileEx(arc,members[i],SFILE_OPEN_FROM_MPQ,&part);
        if (ok) {
            ok=SFileGetFileSize(part,NULL)>0;
            SFileCloseFile(part);
        }
    }
    SFileCloseArchive(arc);
    return ok || fail("Missing map metadata or terrain: %.180s",id);
}

/* Only publish a complete, unambiguous snapshot. A failed refresh leaves references usable. */
bool project_refresh(void) {
    project_t next={0};
    strcpy(next.root,project.root);
    if (!manifest(&next)) return false;
    for (int i=0;i<PR_COUNT;i++)
        if (!scan(&next,i,project_dirs[i])) goto invalid;
    if (next.count) qsort(next.items,next.count,sizeof(*next.items),by_path);
    for (size_t i=1;i<next.count;i++) {
        if (!by_path(next.items+i-1,next.items+i)) {
            fail("Name collision: %.100s and %.100s",next.items[i-1].path,next.items[i].path);
            goto invalid;
        }
    }
    char id[64];
    snprintf(id,sizeof(id),"Maps/Editor/%s",next.entry);
    const projectItem_t *entry=lookup(&next,id);
    if (!entry || strcmp(entry->path,id) || !entry->bytes) {
        fail("Startup map missing, empty or wrong case: %s",id);
        goto invalid;
    }
    if (!project_archive(next.root,id)) goto invalid;
    release(&project);
    project=next;
    project_error[0]=0;
    return true;
invalid:
    release(&next);
    return false;
}

/* Portable layout first, then the standard in-tree build/bin location. Never depend on the caller's cwd. */
static bool paths(const char *root, const char *data) {
    char *base=SDL_GetBasePath();
    if (!base) return fail("Cannot locate the application folder");
    char file[2*PROJECT_PATH];
    if (!root) {
        struct stat st;
        int n=snprintf(file,sizeof(file),"%s../Project/" PROJECT_FILE,base);
        bool portable=n>=0 && n<(int)sizeof(file) && !stat(file,&st);
        const char *dir=portable ? "../Project" : "../../games/" BZ_GAME "/Project";
        snprintf(file,sizeof(file),"%s%s",base,dir);
        root=file;
    }
    size_t len=strlen(root);
    while (len>1 && strchr("/\\",root[len-1])) len--;
    if (len>strlen(PROJECT_FILE) && !strcmp(root+len-strlen(PROJECT_FILE),PROJECT_FILE) &&
        strchr("/\\",root[len-strlen(PROJECT_FILE)-1])) len-=strlen(PROJECT_FILE)+1;
    if (!data) data=getenv("WARCRAFT_III_PATH");
    bool ok=len && len<sizeof(project.root);
    if (ok) {
        memcpy(project.root,root,len);
        project.root[len]=0;
    }
    int n=data ? snprintf(archives,sizeof(archives),"%s",data) : snprintf(archives,sizeof(archives),"%s../Data",base);
    SDL_free(base);
    if (n>0 && n<(int)sizeof(archives))
        while (n>1 && strchr("/\\",archives[n-1])) archives[--n]=0;
    if (!ok || n<=0 || n>=(int)sizeof(archives)-20) return fail("Invalid project or archive folder length");
    return true;
}

/* Shared CLI. Negative means continue into the real application, otherwise return the diagnostic exit code. */
int project_start(int argc, const char *const *argv) {
    const char *root=NULL, *data=NULL, *query=NULL;
    bool list=false, check=false;
    for (int i=1;i<argc;i++) {
        const char *s=argv[i];
        if (!strcmp(s,"--list")) list=true;
        else if (!strcmp(s,"--check")) check=true;
        else if (!strcmp(s,"-project") || !strcmp(s,"-data") || !strcmp(s,"--lookup")) {
            if (++i>=argc || !*argv[i]) { fprintf(stderr,"Missing value for %s\n",s); return 2; }
            if (!strcmp(s,"-project")) root=argv[i];
            else if (!strcmp(s,"-data")) data=argv[i];
            else query=argv[i];
        }
    }
    if (!paths(root,data) || !project_refresh()) {
        fprintf(stderr,PROJECT_TITLE " | %s\n",project_error);
        return 2;
    }
    atexit(close_project);
    fprintf(stderr,PROJECT_TITLE " | %s | %zu files | entry %s\n",project.root,project.count,project.entry);
    if (query) {
        const projectItem_t *item=project_find(query);
        if (!item) { fprintf(stderr,"No project file: %s\n",query); return 2; }
        puts(item->path);
        return 0;
    }
    if (list)
        for (size_t i=0;i<project.count;i++)
            printf("%s\t%lld\n",project.items[i].path,project.items[i].bytes);
    return list || check ? 0 : -1;
}
