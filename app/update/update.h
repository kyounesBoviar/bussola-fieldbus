/* update.h - checking for, downloading and installing new versions of
 * Bussola from the project's GitHub Releases.
 *
 * Where updates come from
 *   Every release made by .github/workflows/release.yml carries a small
 *   manifest, bussola-latest.json, next to the programs. GitHub serves the
 *   newest release's copy at a fixed address (BS_UPD_MANIFEST_URL). The
 *   manifest names, for each target, the files to download and their
 *   SHA-256.
 *
 * Safety rules (docs/SECURITY.md)
 *   - HTTPS only, to github.com, for one fixed repository; redirects only to
 *     HTTPS. No address is ever taken from the manifest: download addresses
 *     are built from the fixed repository, the version and a file name that
 *     may contain only letters, digits, '.', '-' and '_'.
 *   - Every file is checked against its SHA-256 before anything is replaced.
 *   - Nothing is installed without the user pressing "Update and restart".
 *   - Files are written only to a new private folder and to the folder of
 *     the running program; no administrator rights are asked for.
 */
#ifndef BS_UPDATE_H
#define BS_UPDATE_H
#include <stddef.h>
#include <stdint.h>

#define BS_UPD_REPO          "kyounesBoviar/bussola-fieldbus"
#define BS_UPD_MANIFEST_URL  "https://github.com/" BS_UPD_REPO "/releases/latest/download/bussola-latest.json"
#define BS_UPD_RELEASES_URL  "https://github.com/" BS_UPD_REPO "/releases"
#define BS_UPD_MANIFEST_MAX  (64u * 1024u)
#define BS_UPD_FILE_MAX      (200u * 1024u * 1024u)
#define BS_UPD_MAX_FILES     4

typedef struct {
    char name[96];        /* asset name in the release */
    char install_as[64];  /* file name in the program folder (Windows); empty elsewhere */
    char sha256[65];
    char url[320];        /* built here, never read from the manifest */
} bs_upd_file_t;

typedef struct {
    char version[24];     /* "0.2.1" */
    char date[32];
    char notes[512];
    bs_upd_file_t files[BS_UPD_MAX_FILES];
    int n_files;
} bs_upd_info_t;

/* Target of this build: "macos-arm64", "macos-x64", "windows-x64", "linux-x64", ... */
const char *bs_upd_target(void);

/* Compares dotted versions ("0.10.2" > "0.9.9"); returns <0, 0, >0. */
int bs_upd_compare(const char *a, const char *b);

/* Parses a manifest for one target. 0, or -1 with a reason. */
int bs_upd_parse(const char *json, size_t len, const char *target, bs_upd_info_t *out,
                 char *err, size_t errlen);

/* Downloads and parses the manifest; *newer = 1 when its version is above
 * this program's. 0, or -1 with a reason. Blocking: call from a thread. */
int bs_upd_check(bs_upd_info_t *out, int *newer, char *err, size_t errlen);

/* Downloads every file of info into a new private folder (dir_out) and
 * checks each SHA-256. 0, or -1 with a reason. Blocking. */
int bs_upd_download(const bs_upd_info_t *info, char *dir_out, size_t dir_cap,
                    void (*progress)(void *user, const char *line), void *user,
                    char *err, size_t errlen);

/* ---- per system (macos/src/update_macos.c, windows/src/update_win.c, ...) */

/* HTTPS GET of url into a file (dest) or, when dest is NULL, into a new
 * buffer (*mem, *len; free() it). Fails above max bytes. When sha_out is not
 * NULL it receives the SHA-256 (hex) of what was received. 0 or -1. */
int bs_upd_plat_fetch(const char *url, const char *dest, char **mem, size_t *len, size_t max,
                      char sha_out[65], char *err, size_t errlen);

/* Creates a new folder only this user can read, for one update. 0 or -1. */
int bs_upd_plat_tempdir(char *out, size_t cap);

/* 1 when this copy of Bussola can replace itself (it runs from a folder the
 * user may write); otherwise 0 and why, with what to do instead. */
int bs_upd_plat_can_install(char *why, size_t cap);

/* Replaces the running program with the verified files in dir and starts the
 * new version once this one has quit. The caller must quit right after a
 * success. 0, or -1 with a reason (nothing was changed). */
int bs_upd_plat_install(const bs_upd_info_t *info, const char *dir, char *err, size_t errlen);

/* Removes what an earlier update left behind (Windows: *.old). */
void bs_upd_plat_cleanup(void);

/* Opens a web page in the user's browser (the release notes). */
void bs_upd_plat_open_url(const char *url);

#endif
