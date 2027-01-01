/* The project chooses content and edition. The existing game module owns the simulation. */
#include "common/common.h"
#include "project.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static bool installed(const char *file) {
    char path[PROJECT_PATH];
    struct stat st;
    int n=snprintf(path,sizeof(path),"%s/%s",project_data(),file);
    return n>0 && n<(int)sizeof(path) && !stat(path,&st) && S_ISREG(st.st_mode) && st.st_size>0;
}

/* Called once after engine argument parsing. Return a loose content mount, never scan source files as MPQs. */
const char *Project_Startup(int argc, const char *const *argv) {
    int rc=project_start(argc,argv);
    if (rc>=0) exit(rc);
    const char *map=Cvar_String("map","");
    char path[64];
    bool direct=*map!=0;
    if (!direct) {
        snprintf(path,sizeof(path),"Maps/Editor/%s",project.entry);
        map=path;
    }
    const projectItem_t *entry=project_find(map);
    const char *dot=entry ? strrchr(entry->path,'.') : NULL;
    if (!entry || !entry->bytes || entry->group!=PR_MAPS || !dot || (strcmp(dot,".w3x") && strcmp(dot,".w3m"))) {
        fprintf(stderr,"Missing or invalid project map: %s\n",map);
        exit(2);
    }
    if (direct && !project_archive(project.root,entry->path)) {
        fprintf(stderr,"%s\n",project_error);
        exit(2);
    }
    bool tft=dot[3]=='x';
    if (!installed("War3.mpq") || (tft && !installed("War3x.mpq"))) {
        fprintf(stderr,"Set -data to your Warcraft III archives. Required: War3.mpq%s\n",tft ? " and War3x.mpq":"");
        exit(2);
    }
    Cvar_Set("data",project_data());
    Cvar_Set("fs_expansion",tft ? "1":"0");
    Cvar_Set("map",entry->path);
    fprintf(stderr,PROJECT_TITLE " | Starting %s\n",entry->path);
    return project.root;
}
