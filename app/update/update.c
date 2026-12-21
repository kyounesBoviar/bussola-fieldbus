/* update.c - the part of the updater that is the same on every system:
 * the manifest, version comparison, download and SHA-256 check.
 * See update.h for where updates come from and the safety rules. */
#include "update.h"
#include "../../common/include/bs_version.h"
#include "../../common/core/registry/json.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *bs_upd_target(void)
{
#if defined(__APPLE__)
#  if defined(__aarch64__) || defined(__arm64__)
    return "macos-arm64";
#  else
    return "macos-x64";
#  endif
#elif defined(_WIN32)
#  if defined(_M_ARM64) || defined(__aarch64__)
    return "windows-arm64";
#  elif defined(_WIN64)
    return "windows-x64";
#  else
    return "windows-x86";
#  endif
#else
#  if defined(__aarch64__)
    return "linux-arm64";
#  else
    return "linux-x64";
#  endif
#endif
}

int bs_upd_compare(const char *a, const char *b)
{
    while (*a != '\0' || *b != '\0') {
        unsigned long x = 0u, y = 0u;
        while (isdigit((unsigned char)*a)) { x = x * 10u + (unsigned long)(*a - '0'); a++; }
        while (isdigit((unsigned char)*b)) { y = y * 10u + (unsigned long)(*b - '0'); b++; }
        if (x != y) return (x > y) ? 1 : -1;
        if (*a == '.') a++;
        if (*b == '.') b++;
        if (*a != '\0' && !isdigit((unsigned char)*a)) break; /* "-rc1" and the like end the numbers */
        if (*b != '\0' && !isdigit((unsigned char)*b)) break;
    }
    return 0;
}

static void set_err(char *err, size_t n, const char *msg)
{
    if (err != NULL && n > 0u) (void)snprintf(err, n, "%s", msg);
}

/* Only these characters may appear in a file name taken from the manifest,
 * so it can never leave its folder or change the download address. */
static int safe_name(const char *s)
{
    size_t i, n = strlen(s);
    if (n == 0u || n > 90u || s[0] == '.') return 0;
    for (i = 0u; i < n; i++) {
        char c = s[i];
        if (!(isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_')) return 0;
    }
    return 1;
}

static int safe_version(const char *s)
{
    size_t i, n = strlen(s);
    if (n == 0u || n > 20u || !isdigit((unsigned char)s[0])) return 0;
    for (i = 0u; i < n; i++) {
        if (!(isdigit((unsigned char)s[i]) || s[i] == '.')) return 0;
    }
    return 1;
}

static int hex64(const char *s)
{
    size_t i;
    if (strlen(s) != 64u) return 0;
    for (i = 0u; i < 64u; i++) {
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return 0;
    }
    return 1;
}

/* Where a file may be installed: only the program's own names. */
static int allowed_install_as(const char *s)
{
    return s[0] == '\0' || strcmp(s, "Bussola.exe") == 0 || strcmp(s, "bussola-cli.exe") == 0;
}

int bs_upd_parse(const char *json, size_t len, const char *target, bs_upd_info_t *out,
                 char *err, size_t errlen)
{
    size_t epos = 0u;
    bs_json_t *root = bs_json_parse(json, len, &epos);
    const bs_json_t *targets, *t, *files, *f;
    int rc = -1;
    memset(out, 0, sizeof(*out));
    if (root == NULL) { set_err(err, errlen, "the release manifest is not valid JSON"); return -1; }
    if (strcmp(bs_json_str(root, "format", ""), "bussola-release/1") != 0) {
        set_err(err, errlen, "the release manifest has an unknown format");
        goto done;
    }
    (void)snprintf(out->version, sizeof(out->version), "%s", bs_json_str(root, "version", ""));
    (void)snprintf(out->date, sizeof(out->date), "%s", bs_json_str(root, "date", ""));
    (void)snprintf(out->notes, sizeof(out->notes), "%s", bs_json_str(root, "notes", ""));
    if (!safe_version(out->version)) { set_err(err, errlen, "the release manifest has no valid version"); goto done; }
    targets = bs_json_get(root, "targets");
    t = (targets != NULL) ? bs_json_get(targets, target) : NULL;
    if (t == NULL) {
        char m[128];
        (void)snprintf(m, sizeof(m), "this release has no download for %s", target);
        set_err(err, errlen, m);
        goto done;
    }
    files = bs_json_get(t, "files");
    if (files == NULL || files->type != BS_J_ARR || files->child == NULL) {
        set_err(err, errlen, "the release manifest lists no files");
        goto done;
    }
    for (f = files->child; f != NULL; f = f->next) {
        bs_upd_file_t *u;
        if (out->n_files >= BS_UPD_MAX_FILES) { set_err(err, errlen, "too many files in the release manifest"); goto done; }
        u = &out->files[out->n_files];
        (void)snprintf(u->name, sizeof(u->name), "%s", bs_json_str(f, "name", ""));
        (void)snprintf(u->install_as, sizeof(u->install_as), "%s", bs_json_str(f, "install_as", ""));
        (void)snprintf(u->sha256, sizeof(u->sha256), "%s", bs_json_str(f, "sha256", ""));
        if (!safe_name(u->name) || !hex64(u->sha256) || !allowed_install_as(u->install_as)) {
            set_err(err, errlen, "the release manifest has a file entry that is not allowed");
            goto done;
        }
        {
            char ver[sizeof(out->version)], name[sizeof(u->name)];
            memcpy(ver, out->version, sizeof(ver));
            memcpy(name, u->name, sizeof(name));
            (void)snprintf(u->url, sizeof(u->url), "https://github.com/%s/releases/download/v%s/%s",
                           BS_UPD_REPO, ver, name);
        }
        out->n_files++;
    }
    rc = 0;
done:
    bs_json_free(root);
    return rc;
}

int bs_upd_check(bs_upd_info_t *out, int *newer, char *err, size_t errlen)
{
    char *mem = NULL;
    size_t len = 0u;
    int rc;
    *newer = 0;
    if (bs_upd_plat_fetch(BS_UPD_MANIFEST_URL, NULL, &mem, &len, BS_UPD_MANIFEST_MAX, NULL, err, errlen) != 0) {
        return -1;
    }
    rc = bs_upd_parse(mem, len, bs_upd_target(), out, err, errlen);
    free(mem);
    if (rc != 0) return -1;
    *newer = (bs_upd_compare(out->version, BUSSOLA_VERSION) > 0) ? 1 : 0;
    return 0;
}

int bs_upd_download(const bs_upd_info_t *info, char *dir_out, size_t dir_cap,
                    void (*progress)(void *user, const char *line), void *user,
                    char *err, size_t errlen)
{
    int i;
    char line[200];
    if (bs_upd_plat_tempdir(dir_out, dir_cap) != 0) {
        set_err(err, errlen, "cannot create a private folder for the download");
        return -1;
    }
    for (i = 0; i < info->n_files; i++) {
        const bs_upd_file_t *u = &info->files[i];
        char path[700], got[65];
        (void)snprintf(path, sizeof(path), "%s/%s", dir_out, u->name);
        if (progress != NULL) {
            (void)snprintf(line, sizeof(line), "Downloading %s", u->name);
            progress(user, line);
        }
        if (bs_upd_plat_fetch(u->url, path, NULL, NULL, BS_UPD_FILE_MAX, got, err, errlen) != 0) return -1;
        if (strcmp(got, u->sha256) != 0) {
            (void)snprintf(line, sizeof(line), "%s failed its SHA-256 check; nothing was installed", u->name);
            set_err(err, errlen, line);
            return -1;
        }
        if (progress != NULL) {
            (void)snprintf(line, sizeof(line), "%s: SHA-256 checked", u->name);
            progress(user, line);
        }
    }
    return 0;
}
