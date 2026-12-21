/* update_macos.c - downloading and installing updates on macOS.
 *
 * Download: /usr/bin/curl, which every macOS has, started directly with
 * posix_spawn (no shell, so nothing in an address can become a command),
 * limited to HTTPS for the request and for every redirect.
 * Install: the new Bussola.app is unpacked with /usr/bin/ditto into the
 * private download folder, checked, and swapped in by a short script that
 * waits for this program to quit, then opens the new version. Files fetched
 * by curl carry no quarantine flag, so Gatekeeper does not stop the new app;
 * the release build is ad-hoc signed, as Apple Silicon requires.
 * The command-line program in ~/.local/bin is a link into the app, so it is
 * updated with it. */
#include "../../app/update/update.h"
#include "../../app/update/sha256.h"
#include "../../common/include/bs_version.h"

#include <errno.h>
#include <limits.h>
#include <mach-o/dyld.h>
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

/* Runs a program with arguments, waits, returns its exit status or -1. */
static int run(const char *const argv[])
{
    pid_t pid;
    int st = 0;
    if (posix_spawn(&pid, argv[0], NULL, NULL, (char *const *)argv, environ) != 0) return -1;
    while (waitpid(pid, &st, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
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
    (void)snprintf(ua, sizeof(ua), "Bussola/%s (macOS)", BUSSOLA_VERSION);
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
        if (code < 0) set_err(err, errlen, "cannot start /usr/bin/curl");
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

/* Path of the running Bussola.app, or -1 when this program is not inside one. */
static int app_path(char *out, size_t cap)
{
    char exe[PATH_MAX], real[PATH_MAX];
    uint32_t n = (uint32_t)sizeof(exe);
    const char *suffix = ".app/Contents/MacOS/Bussola";
    size_t L, sl = strlen(suffix);
    if (_NSGetExecutablePath(exe, &n) != 0 || realpath(exe, real) == NULL) return -1;
    L = strlen(real);
    if (L <= sl || strcmp(real + L - sl, suffix) != 0) return -1;
    real[L - sl + 4u] = '\0';                       /* keep ".app" */
    (void)snprintf(out, cap, "%s", real);
    return 0;
}

int bs_upd_plat_can_install(char *why, size_t cap)
{
    char app[PATH_MAX], parent[PATH_MAX], *slash;
    if (app_path(app, sizeof(app)) != 0) {
        set_err(why, cap, "This copy is not running from Bussola.app. Install the app with macos/install.sh.");
        return 0;
    }
    if (strstr(app, "/AppTranslocation/") != NULL) {
        set_err(why, cap, "macOS is running this copy from a protected location. Move Bussola to your "
                          "Applications folder, open it from there, then update.");
        return 0;
    }
    (void)snprintf(parent, sizeof(parent), "%s", app);
    slash = strrchr(parent, '/');
    if (slash != NULL) *slash = '\0';
    if (access(parent, W_OK) != 0 || access(app, W_OK) != 0) {
        set_err(why, cap, "Bussola is installed in a folder you cannot change (for all users). "
                          "Download the new version from the releases page, or reinstall with macos/install.sh.");
        return 0;
    }
    return 1;
}

/* Writes s into f as one shell word in single quotes. */
static void put_quoted(FILE *f, const char *s)
{
    fputc('\'', f);
    for (; *s != '\0'; s++) {
        if (*s == '\'') fputs("'\\''", f); else fputc(*s, f);
    }
    fputc('\'', f);
}

int bs_upd_plat_install(const bs_upd_info_t *info, const char *dir, char *err, size_t errlen)
{
    char app[PATH_MAX], zip[PATH_MAX + 128], unz[PATH_MAX + 16], newapp[PATH_MAX + 32];
    char probe[PATH_MAX + 64], script[PATH_MAX + 16], why[256];
    FILE *f;
    pid_t pid;
    if (!bs_upd_plat_can_install(why, sizeof(why))) { set_err(err, errlen, why); return -1; }
    if (app_path(app, sizeof(app)) != 0 || info->n_files < 1) { set_err(err, errlen, "nothing to install"); return -1; }
    (void)snprintf(zip, sizeof(zip), "%s/%s", dir, info->files[0].name);
    (void)snprintf(unz, sizeof(unz), "%s/new", dir);
    {
        const char *argv[] = { "/usr/bin/ditto", "-x", "-k", zip, unz, NULL };
        if (run(argv) != 0) { set_err(err, errlen, "cannot unpack the new version"); return -1; }
    }
    (void)snprintf(newapp, sizeof(newapp), "%s/Bussola.app", unz);
    (void)snprintf(probe, sizeof(probe), "%s/Contents/MacOS/Bussola", newapp);
    if (access(probe, X_OK) != 0) { set_err(err, errlen, "the downloaded file does not contain Bussola.app"); return -1; }

    (void)snprintf(script, sizeof(script), "%s/apply.sh", dir);
    f = fopen(script, "w");
    if (f == NULL) { set_err(err, errlen, "cannot write the update script"); return -1; }
    fprintf(f, "#!/bin/sh\n# Bussola update: wait for the old version to quit, swap, start the new one.\n");
    fprintf(f, "PID=%ld\nAPP=", (long)getpid()); put_quoted(f, app);
    fprintf(f, "\nNEW="); put_quoted(f, newapp);
    fprintf(f, "\nDIR="); put_quoted(f, dir);
    fprintf(f, "\nn=0\nwhile kill -0 \"$PID\" 2>/dev/null && [ $n -lt 300 ]; do sleep 0.1; n=$((n+1)); done\n"
               "rm -rf \"$APP.old\"\n"
               "if mv \"$APP\" \"$APP.old\"; then\n"
               "  if mv \"$NEW\" \"$APP\"; then rm -rf \"$APP.old\"; else mv \"$APP.old\" \"$APP\"; fi\n"
               "fi\n"
               "/usr/bin/open \"$APP\"\n"
               "rm -rf \"$DIR\"\n");
    fclose(f);
    (void)chmod(script, 0700);
    {
        const char *argv[] = { "/bin/sh", script, NULL };
        posix_spawnattr_t at;
        int rc;
        (void)posix_spawnattr_init(&at);
#ifdef POSIX_SPAWN_SETSID
        (void)posix_spawnattr_setflags(&at, (short)POSIX_SPAWN_SETSID);
#endif
        rc = posix_spawn(&pid, argv[0], NULL, &at, (char *const *)argv, environ);
        (void)posix_spawnattr_destroy(&at);
        if (rc != 0) { set_err(err, errlen, "cannot start the update script"); return -1; }
    }
    return 0;
}

void bs_upd_plat_cleanup(void)
{
    char app[PATH_MAX], old[PATH_MAX + 8];
    if (app_path(app, sizeof(app)) != 0) return;
    (void)snprintf(old, sizeof(old), "%s.old", app);
    if (access(old, F_OK) == 0) {
        const char *argv[] = { "/bin/rm", "-rf", old, NULL };
        (void)run(argv);
    }
}

void bs_upd_plat_open_url(const char *url)
{
    const char *argv[] = { "/usr/bin/open", url, NULL };
    pid_t pid;
    if (strncmp(url, "https://", 8u) != 0) return;
    (void)posix_spawn(&pid, argv[0], NULL, NULL, (char *const *)argv, environ);
}
