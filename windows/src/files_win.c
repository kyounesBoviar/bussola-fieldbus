/* files_win.c - private data folder and atomic writes on Windows.
 * Folder: %BUSSOLA_HOME%, else %APPDATA%\Bussola\devices (the roaming
 * application data folder, readable only by the user through the profile's
 * default access rights). Atomic replace: write a temporary file, then
 * MoveFileEx with MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>

#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char bs_plat_path_sep(void) { return '\\'; }

static int mkdir_p(const char *path)
{
    char tmp[MAX_PATH];
    size_t i, n = strlen(path);
    if (n >= sizeof(tmp)) return BS_E_ARG;
    memcpy(tmp, path, n + 1u);
    for (i = 3u; i <= n; i++) { /* skip "C:\" */
        if (tmp[i] == '\\' || tmp[i] == '/' || tmp[i] == '\0') {
            char c = tmp[i];
            tmp[i] = '\0';
            if (!CreateDirectoryA(tmp, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return BS_E_IO;
            tmp[i] = c;
        }
    }
    return BS_OK;
}

int bs_plat_devices_dir(char *out, size_t n)
{
    char base[MAX_PATH];
    const char *env = getenv("BUSSOLA_HOME");
    if (env != NULL && env[0] != '\0') {
        snprintf(out, n, "%s\\devices", env);
    } else if (SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, 0, base) == S_OK) {
        snprintf(out, n, "%s\\Bussola\\devices", base);
    } else {
        const char *ad = getenv("APPDATA");
        if (ad == NULL) return BS_E_NOTFOUND;
        snprintf(out, n, "%s\\Bussola\\devices", ad);
    }
    return mkdir_p(out);
}

int bs_plat_write_file_atomic(const char *path, const char *data, size_t len)
{
    char tmp[MAX_PATH + 32];
    HANDLE h;
    DWORD w = 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return BS_E_IO;
    if (!WriteFile(h, data, (DWORD)len, &w, NULL) || w != (DWORD)len || !FlushFileBuffers(h)) {
        CloseHandle(h);
        DeleteFileA(tmp);
        return BS_E_IO;
    }
    CloseHandle(h);
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(tmp);
        return BS_E_IO;
    }
    return BS_OK;
}

int bs_plat_list_dir(const char *dir, const char *suffix,
                     void (*fn)(const char *path, void *user), void *user)
{
    char pattern[MAX_PATH + 8];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int n = 0;
    snprintf(pattern, sizeof(pattern), "%s\\*%s", dir, suffix);
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        char p[MAX_PATH + 64];
        if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0u) continue;
        snprintf(p, sizeof(p), "%s\\%s", dir, fd.cFileName);
        fn(p, user);
        n++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}

int bs_plat_remove_file(const char *path) { return DeleteFileA(path) ? BS_OK : BS_E_IO; }
