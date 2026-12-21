/* files_linux.c - private data folder and atomic writes on Linux.
 * Folder: $BUSSOLA_HOME, else $XDG_CONFIG_HOME/bussola/devices, else
 * ~/.config/bussola/devices (XDG Base Directory Specification). Created
 * with mode 0700, files 0600: device files can hold addresses and names of
 * a site, so other users of the machine cannot read them. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

char bs_plat_path_sep(void) { return '/'; }

static int mkdir_p(const char *path)
{
    char tmp[512];
    size_t i, n = strlen(path);
    if (n >= sizeof(tmp)) return BS_E_ARG;
    memcpy(tmp, path, n + 1u);
    for (i = 1u; i <= n; i++) {
        if (tmp[i] == '/' || tmp[i] == '\0') {
            char c = tmp[i];
            tmp[i] = '\0';
            if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return BS_E_IO;
            tmp[i] = c;
        }
    }
    return BS_OK;
}

int bs_plat_devices_dir(char *out, size_t n)
{
    const char *env = getenv("BUSSOLA_HOME");
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    if (env != NULL && env[0] == '/') {
        snprintf(out, n, "%s/devices", env);
    } else if (xdg != NULL && xdg[0] == '/') {
        snprintf(out, n, "%s/bussola/devices", xdg);
    } else {
        if (home == NULL || home[0] != '/') {
            struct passwd *pw = getpwuid(getuid());
            home = (pw != NULL) ? pw->pw_dir : "/tmp";
        }
        snprintf(out, n, "%s/.config/bussola/devices", home);
    }
    return mkdir_p(out);
}

int bs_plat_write_file_atomic(const char *path, const char *data, size_t len)
{
    char tmp[600];
    int fd;
    size_t done = 0u;
    snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", path, (long)getpid());
    fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_TRUNC, 0600);
    if (fd < 0) return BS_E_IO;
    while (done < len) {
        ssize_t w = write(fd, data + done, len - done);
        if (w < 0) {
            if (errno == EINTR) continue;
            close(fd);
            unlink(tmp);
            return BS_E_IO;
        }
        done += (size_t)w;
    }
    if (fsync(fd) != 0 || close(fd) != 0) {
        unlink(tmp);
        return BS_E_IO;
    }
    if (rename(tmp, path) != 0) {
        unlink(tmp);
        return BS_E_IO;
    }
    return BS_OK;
}

int bs_plat_list_dir(const char *dir, const char *suffix,
                     void (*fn)(const char *path, void *user), void *user)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    size_t sl = strlen(suffix);
    int n = 0;
    if (d == NULL) return 0;
    while ((e = readdir(d)) != NULL) {
        char p[600];
        struct stat st;
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.' || l < sl || strcmp(e->d_name + l - sl, suffix) != 0) continue;
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        if (lstat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue; /* no symlinks, no folders */
        fn(p, user);
        n++;
    }
    closedir(d);
    return n;
}

int bs_plat_remove_file(const char *path) { return unlink(path) == 0 ? BS_OK : BS_E_IO; }
