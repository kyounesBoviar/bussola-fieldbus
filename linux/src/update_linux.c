/* update_linux.c - checking for updates on Linux.
 * Linux is not a target of the windowed app: the check works (curl, HTTPS
 * only, started without a shell), but installing is left to the package
 * manager or linux/install.sh, so a .deb stays under dpkg's control. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../../app/update/update.h"
#include "../../app/update/sha256.h"
#include "../../common/include/bs_version.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <spawn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void set_err(char *err, size_t n, const char *msg)
{
    if (err != NULL && n > 0u) (void)snprintf(err, n, "%s", msg);
}


/* Like run(), with the program's standard output written to the file out. */
static int run_to(const char *const argv[], const char *out)
{
    pid_t pid;
    int st = 0, rc;
    posix_spawn_file_actions_t fa;
    if (posix_spawn_file_actions_init(&fa) != 0) return -1;
    (void)posix_spawn_file_actions_addopen(&fa, 1, out, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    rc = posix_spawn(&pid, argv[0], &fa, NULL, (char *const *)argv, environ);
    (void)posix_spawn_file_actions_destroy(&fa);
    if (rc != 0) return -1;
    while (waitpid(pid, &st, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static const char *curl_reason(int code)
{
    switch (code) {
    case 6: return "no internet connection (the name github.com cannot be resolved)";
    case 7: return "cannot reach github.com";
    case 22: return "no release has been published on GitHub yet";
    case 28: return "the download timed out";
    case 35: case 51: case 58: case 60: return "the secure connection to GitHub could not be verified";
    case 63: return "the file is larger than allowed";
    default: return "the download failed";
    }
}

int bs_upd_plat_tempdir(char *out, size_t cap)
{
    const char *t = getenv("TMPDIR");
    char tmpl[PATH_MAX];
    if (t == NULL || t[0] == '\0') t = "/tmp";
    (void)snprintf(tmpl, sizeof(tmpl), "%s%sbussola-update.XXXXXX", t, t[strlen(t) - 1u] == '/' ? "" : "/");
    if (mkdtemp(tmpl) == NULL) return -1;           /* created with mode 0700 */
    (void)snprintf(out, cap, "%s", tmpl);
    return 0;
}

int bs_upd_plat_fetch(const char *url, const char *dest, char **mem, size_t *len, size_t max,
                      char sha_out[65], char *err, size_t errlen)
{
    char tmpdir[PATH_MAX], tmpfile[PATH_MAX + 32], maxs[32], ua[48], codefile[PATH_MAX + 64];
    const char *out = dest;
    int code, http = 0;
    if (strncmp(url, "https://", 8u) != 0) { set_err(err, errlen, "only HTTPS addresses are used"); return -1; }
    if (dest == NULL) {
        if (bs_upd_plat_tempdir(tmpdir, sizeof(tmpdir)) != 0) { set_err(err, errlen, "cannot create a temporary folder"); return -1; }
        (void)snprintf(tmpfile, sizeof(tmpfile), "%s/download", tmpdir);
        out = tmpfile;
    }
    (void)snprintf(maxs, sizeof(maxs), "%lu", (unsigned long)max);
    (void)snprintf(ua, sizeof(ua), "Bussola/%s (Linux)", BUSSOLA_VERSION);
    {
        /* No --fail: newer curl reports an HTTP error with varying exit codes
         * (22, or 56 over HTTP/2), so the status is written out and checked here. */
        const char *argv[] = { "/usr/bin/curl", "--silent", "--location",
                               "--proto", "=https", "--proto-redir", "=https", "--max-time", "300",
                               "--connect-timeout", "15", "--max-filesize", maxs, "--user-agent", ua,
                               "--write-out", "%{http_code}", "--output", out, url, NULL };
        FILE *cf;
        (void)snprintf(codefile, sizeof(codefile), "%s.status", out);
        code = run_to(argv, codefile);
        cf = fopen(codefile, "r");
        if (cf != NULL) { if (fscanf(cf, "%d", &http) != 1) http = 0; fclose(cf); }
        (void)remove(codefile);
    }
    if (code != 0 || http != 200) {
        if (code < 0) set_err(err, errlen, "cannot start /usr/bin/curl (install curl)");
        else if (code == 0 && http == 404) set_err(err, errlen, "no release has been published on GitHub yet");
        else if (code == 0 && err != NULL && errlen > 0u) (void)snprintf(err, errlen, "GitHub answered HTTP %d", http);
        else if (err != NULL && errlen > 0u) (void)snprintf(err, errlen, "%s (curl exit code %d)", curl_reason(code), code);
        if (dest == NULL) { (void)remove(tmpfile); (void)rmdir(tmpdir); } else (void)remove(dest);
        return -1;
    }
    if (sha_out != NULL && bs_sha256_file_hex(out, sha_out) != 0) {
        set_err(err, errlen, "cannot read the downloaded file");
        return -1;
    }
    if (dest == NULL) {
        FILE *f = fopen(tmpfile, "rb");
        long n;
        char *buf = NULL;
        int ok = 0;
        if (f != NULL && fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) >= 0 && (size_t)n <= max &&
            fseek(f, 0, SEEK_SET) == 0 && (buf = (char *)malloc((size_t)n + 1u)) != NULL &&
            fread(buf, 1u, (size_t)n, f) == (size_t)n) {
            buf[n] = '\0';
            *mem = buf;
            *len = (size_t)n;
            ok = 1;
        }
        if (f != NULL) fclose(f);
        (void)remove(tmpfile);
        (void)rmdir(tmpdir);
        if (!ok) { free(buf); set_err(err, errlen, "cannot read the downloaded file"); return -1; }
    }
    return 0;
}

int bs_upd_plat_can_install(char *why, size_t cap)
{
    set_err(why, cap, "On Linux, install the new version with the .deb or .tar.gz from the releases page.");
    return 0;
}

int bs_upd_plat_install(const bs_upd_info_t *info, const char *dir, char *err, size_t errlen)
{
    (void)info; (void)dir;
    set_err(err, errlen, "On Linux, install the new version with the .deb or .tar.gz from the releases page.");
    return -1;
}

void bs_upd_plat_cleanup(void) { }

void bs_upd_plat_open_url(const char *url)
{
    const char *argv[] = { "/usr/bin/xdg-open", url, NULL };
    pid_t pid;
    if (strncmp(url, "https://", 8u) != 0) return;
    (void)posix_spawn(&pid, argv[0], NULL, NULL, (char *const *)argv, environ);
}
