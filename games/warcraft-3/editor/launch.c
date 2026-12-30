#include "desktop.h"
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

bool launch_game(const char *base, const char *data, const char *name, bool tft, bool smoke, char *error) {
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
    strcpy(error, "Could not launch openwarcraft3 beside the editor.");
#ifdef _WIN32
    STARTUPINFOA info = {0};
    info.cb = sizeof(info);
    char args[8192];
    snprintf(exe, sizeof(exe), "%sopenwarcraft3.exe", base);
    snprintf(args, sizeof(args), "\"%s\" -data \"%s\" -%s +map %s%s", exe, data, tft ? "tft" : "roc", path,
             smoke ? " +set vid_hidden 1 +camera edge 0 +screenshot 64 +com_frame_limit 85" : "");
    if (!CreateProcessA(exe, args, NULL, NULL, FALSE, 0, NULL, NULL, &info, &child)) return false;
    CloseHandle(child.hThread);
#else
    snprintf(exe, sizeof(exe), "%sopenwarcraft3", base);
    char *args[] = {exe, "-data", (char *)data, tft ? "-tft" : "-roc", "+map", path,
                    "+set", "vid_hidden", "1", "+camera", "edge", "0", "+screenshot", "64",
                    "+com_frame_limit", "85", NULL};
    if (!smoke) args[6] = NULL;
    pid_t pid;
    if (posix_spawn(&pid, exe, NULL, NULL, args, environ)) return false;
    child = pid;
#endif
    return true;
}
