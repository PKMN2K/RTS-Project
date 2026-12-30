#include "desktop.h"
#ifdef BZ_PROJECT_EDITOR
#include "project.h"
#define GAME_EXECUTABLE "starcraft15"
#else
#define GAME_EXECUTABLE "openwarcraft3"
#endif
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static PROCESS_INFORMATION child;
#else
#include <spawn.h>
#include <sys/wait.h>
#include <errno.h>
extern char **environ;
static pid_t child;
#endif

/* Return 0 when idle, 1 while running, 2 on success and -1 on failure. */
int poll_game(void) {
#ifdef _WIN32
    DWORD status;
    if (!child.hProcess) return 0;
    if (WaitForSingleObject(child.hProcess, 0) == WAIT_TIMEOUT) return 1;
    bool ok = GetExitCodeProcess(child.hProcess, &status) && !status;
    CloseHandle(child.hProcess);
    child.hProcess = NULL;
    return ok ? 2 : -1;
#else
    int status;
    if (!child) return 0;
    pid_t done = waitpid(child, &status, WNOHANG);
    if (!done || (done < 0 && errno == EINTR)) return 1;
    child = 0;
    return done > 0 && WIFEXITED(status) && !WEXITSTATUS(status) ? 2 : -1;
#endif
}

bool launch_game(const char *base, const char *data, const char *name, bool tft, bool smoke, bool low_load, char *error) {
    /* Use one argument list for both platforms. The test profile writes a
     * separate config so its renderer settings never replace the normal ones. */
    static char *const economy[] = {
        "-config", "openrealm-low-load.cfg", "+set", "com_maxfps", "30",
        "+set", "vid_native", "0", "+set", "vid_mode", "4",
        "+set", "r_render_scale", "75", "+set", "r_model_detail", "0",
        "+set", "r_texture_quality", "0", "+set", "r_unit_shadows", "0"
    };
    static char *const check[] = {
        "+set", "vid_hidden", "1", "+camera", "edge", "0", "+screenshot", "64",
        "+com_frame_limit", "85"
    };
    char exe[2048], path[96];
    if (poll_game() == 1) {
        strcpy(error, "Close the running test match before starting another.");
        return false;
    }
    if (!valid_name(name) || strlen(base) > sizeof(exe)-32 || strchr(data, '"')) {
        strcpy(error, "Invalid map or installation path.");
        return false;
    }
    snprintf(path, sizeof(path), "Maps/Editor/%s.%s", name, tft ? "w3x" : "w3m");
    strcpy(error, "Could not launch " GAME_EXECUTABLE " beside the editor.");
    char *args[9 + sizeof(economy)/sizeof(*economy) + sizeof(check)/sizeof(*check)] =
        {exe, "-data", (char *)data, tft ? "-tft":"-roc"};
    int count=4;
#ifdef BZ_PROJECT_EDITOR
    if (strchr(project.root,'"')) return false;
    args[count++]="-project";
    args[count++]=project.root;
#endif
    if (low_load) {
        memcpy(args+count,economy,sizeof(economy));
        count+=sizeof(economy)/sizeof(*economy);
    }
    args[count++]="+map";
    args[count++]=path;
    if (smoke) memcpy(args+count,check,sizeof(check));
#ifdef _WIN32
    STARTUPINFOA info = {0};
    info.cb = sizeof(info);
    char command[8192];
    snprintf(exe, sizeof(exe), "%s" GAME_EXECUTABLE ".exe", base);
    int length=snprintf(command,sizeof(command),"\"%s\" -data \"%s\"",exe,data);
    for (int i=3; args[i]; i++) {
        if (length<0 || (size_t)length>=sizeof(command)) return false;
        length+=snprintf(command+length,sizeof(command)-length," \"%s\"",args[i]);
    }
    if (length<0 || (size_t)length>=sizeof(command)) return false;
    if (!CreateProcessA(exe, command, NULL, NULL, FALSE, 0, NULL, NULL, &info, &child)) return false;
    CloseHandle(child.hThread);
#else
    snprintf(exe, sizeof(exe), "%s" GAME_EXECUTABLE, base);
    pid_t pid;
    if (posix_spawn(&pid, exe, NULL, NULL, args, environ)) return false;
    child = pid;
#endif
    return true;
}
