/* update_win.c - downloading and installing updates on Windows.
 *
 * Download: WinHTTP, part of every Windows since XP, over HTTPS only
 * (WINHTTP_FLAG_SECURE); certificates are checked by Windows; redirects are
 * followed only to HTTPS. The SHA-256 is computed while the file is written.
 * Install: a running .exe cannot be overwritten but can be renamed, so each
 * program file is renamed to <name>.old, the verified file is moved into its
 * place, and the new Bussola.exe is started; the .old files are removed at
 * the next start. No administrator rights are used: Bussola updates itself
 * only when it runs from a folder the user owns. Files fetched this way carry
 * no "downloaded from the internet" mark, so SmartScreen does not stop them. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlobj.h>

#include "../../app/update/update.h"
#include "../../app/update/sha256.h"
#include "../../common/include/bs_version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 0x00000800
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

static void set_err(char *err, size_t n, const char *msg)
{
    if (err != NULL && n > 0u) (void)snprintf(err, n, "%s", msg);
}

static int to_w(const char *s, wchar_t *out, int cap)
{
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap) > 0 ? 0 : -1;
}

static int from_w(const wchar_t *s, char *out, int cap)
{
    return WideCharToMultiByte(CP_UTF8, 0, s, -1, out, cap, NULL, NULL) > 0 ? 0 : -1;
}

int bs_upd_plat_tempdir(char *out, size_t cap)
{
    wchar_t base[MAX_PATH], dir[MAX_PATH + 64];
    unsigned i;
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, base))) return -1;
    _snwprintf(dir, MAX_PATH + 63, L"%ls\\Bussola", base); dir[MAX_PATH + 63] = 0;
    (void)CreateDirectoryW(dir, NULL);
    _snwprintf(dir, MAX_PATH + 63, L"%ls\\Bussola\\update", base); dir[MAX_PATH + 63] = 0;
    (void)CreateDirectoryW(dir, NULL);
    for (i = 0u; i < 100u; i++) {
        wchar_t sub[MAX_PATH + 96];
        _snwprintf(sub, MAX_PATH + 95, L"%ls\\%08lx%04x", dir, (unsigned long)GetTickCount(), i);
        sub[MAX_PATH + 95] = 0;
        if (CreateDirectoryW(sub, NULL)) {            /* inherits the profile's private permissions */
            return from_w(sub, out, (int)cap);
        }
    }
    return -1;
}

int bs_upd_plat_fetch(const char *url, const char *dest, char **mem, size_t *len, size_t max,
                      char sha_out[65], char *err, size_t errlen)
{
    wchar_t wurl[1024], host[256], path[1024], ua[64];
    URL_COMPONENTS uc;
    HINTERNET ses = NULL, con = NULL, req = NULL;
    HANDLE fh = INVALID_HANDLE_VALUE;
    DWORD status = 0, sz = sizeof(status), protocols;
    char *buf = NULL;
    size_t total = 0u, cap = 0u;
    bs_sha256_t sh;
    int ok = 0;

    if (strncmp(url, "https://", 8u) != 0) { set_err(err, errlen, "only HTTPS addresses are used"); return -1; }
    if (to_w(url, wurl, 1024) != 0) { set_err(err, errlen, "address too long"); return -1; }
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) {
        set_err(err, errlen, "not an HTTPS address");
        return -1;
    }
    _snwprintf(ua, 63, L"Bussola/%hs (Windows)", BUSSOLA_VERSION); ua[63] = 0;
    bs_sha256_init(&sh);

    ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (ses == NULL) { set_err(err, errlen, "cannot start WinHTTP"); goto out; }
    protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
        protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;   /* older Windows: TLS 1.2 only */
        (void)WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
    }
    (void)WinHttpSetTimeouts(ses, 15000, 15000, 30000, 60000);
    con = WinHttpConnect(ses, host, uc.nPort, 0);
    if (con == NULL) { set_err(err, errlen, "cannot reach github.com"); goto out; }
    req = WinHttpOpenRequest(con, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                             WINHTTP_FLAG_SECURE);
    if (req == NULL) { set_err(err, errlen, "cannot prepare the request"); goto out; }
    {
        DWORD pol = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
        (void)WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &pol, sizeof(pol));
    }
    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, NULL)) {
        DWORD e = GetLastError();
        set_err(err, errlen, (e == ERROR_WINHTTP_SECURE_FAILURE) ? "the secure connection to GitHub could not be verified"
                           : (e == ERROR_WINHTTP_NAME_NOT_RESOLVED) ? "no internet connection (github.com cannot be resolved)"
                           : (e == ERROR_WINHTTP_TIMEOUT) ? "the download timed out" : "cannot reach github.com");
        goto out;
    }
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                             &status, &sz, WINHTTP_NO_HEADER_INDEX) || status != 200u) {
        set_err(err, errlen, status == 404u ? "no release has been published on GitHub yet" : "GitHub refused the download");
        goto out;
    }
    if (dest != NULL) {
        wchar_t wdest[MAX_PATH + 128];
        if (to_w(dest, wdest, MAX_PATH + 128) != 0) { set_err(err, errlen, "path too long"); goto out; }
        fh = CreateFileW(wdest, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (fh == INVALID_HANDLE_VALUE) { set_err(err, errlen, "cannot write the downloaded file"); goto out; }
    }
    for (;;) {
        char chunk[16384];
        DWORD got = 0;
        if (!WinHttpReadData(req, chunk, sizeof(chunk), &got)) { set_err(err, errlen, "the download was interrupted"); goto out; }
        if (got == 0u) break;
        if (total + got > max) { set_err(err, errlen, "the file is larger than allowed"); goto out; }
        bs_sha256_update(&sh, chunk, got);
        if (fh != INVALID_HANDLE_VALUE) {
            DWORD w = 0;
            if (!WriteFile(fh, chunk, got, &w, NULL) || w != got) { set_err(err, errlen, "cannot write the downloaded file"); goto out; }
        } else {
            if (total + got + 1u > cap) {
                size_t nc = (cap == 0u) ? 32768u : cap * 2u;
                char *nb;
                while (nc < total + got + 1u) nc *= 2u;
                nb = (char *)realloc(buf, nc);
                if (nb == NULL) { set_err(err, errlen, "out of memory"); goto out; }
                buf = nb; cap = nc;
            }
            memcpy(buf + total, chunk, got);
        }
        total += got;
    }
    ok = 1;
out:
    if (fh != INVALID_HANDLE_VALUE) { FlushFileBuffers(fh); CloseHandle(fh); }
    if (req != NULL) WinHttpCloseHandle(req);
    if (con != NULL) WinHttpCloseHandle(con);
    if (ses != NULL) WinHttpCloseHandle(ses);
    if (!ok) { free(buf); return -1; }
    if (sha_out != NULL) {
        uint8_t d[32];
        unsigned i;
        bs_sha256_final(&sh, d);
        for (i = 0u; i < 32u; i++) (void)snprintf(sha_out + 2u * i, 3u, "%02x", d[i]);
    }
    if (dest == NULL) {
        if (buf == NULL) buf = (char *)malloc(1u);
        if (buf == NULL) return -1;
        buf[total] = '\0';
        *mem = buf;
        *len = total;
    }
    return 0;
}

/* Folder of the running Bussola.exe (wide), without the trailing backslash. */
static int exe_dir(wchar_t *out, DWORD cap)
{
    wchar_t *slash;
    DWORD n = GetModuleFileNameW(NULL, out, cap);
    if (n == 0u || n >= cap) return -1;
    slash = wcsrchr(out, L'\\');
    if (slash == NULL) return -1;
    *slash = 0;
    return 0;
}

int bs_upd_plat_can_install(char *why, size_t cap)
{
    wchar_t dir[MAX_PATH], probe[MAX_PATH + 32];
    HANDLE h;
    if (exe_dir(dir, MAX_PATH) != 0) { set_err(why, cap, "cannot find the program folder"); return 0; }
    _snwprintf(probe, MAX_PATH + 31, L"%ls\\.bussola-write-test", dir); probe[MAX_PATH + 31] = 0;
    h = CreateFileW(probe, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        set_err(why, cap, "Bussola is in a folder you cannot change (for example Program Files). Move the folder to "
                          "Documents, or download the new version from the releases page.");
        return 0;
    }
    CloseHandle(h);
    return 1;
}

int bs_upd_plat_install(const bs_upd_info_t *info, const char *dir, char *err, size_t errlen)
{
    wchar_t exedir[MAX_PATH], src[MAX_PATH + 128], dst[MAX_PATH + 96], old[MAX_PATH + 104], wdir[MAX_PATH + 64];
    wchar_t done_dst[BS_UPD_MAX_FILES][MAX_PATH + 96];
    char why[256];
    int i, n_done = 0;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    if (!bs_upd_plat_can_install(why, sizeof(why))) { set_err(err, errlen, why); return -1; }
    if (exe_dir(exedir, MAX_PATH) != 0 || to_w(dir, wdir, MAX_PATH + 64) != 0) { set_err(err, errlen, "cannot find the folders"); return -1; }
    for (i = 0; i < info->n_files; i++) {
        wchar_t wname[100], winst[64];
        if (info->files[i].install_as[0] == '\0') continue;
        (void)to_w(info->files[i].name, wname, 100);
        (void)to_w(info->files[i].install_as, winst, 64);
        _snwprintf(src, MAX_PATH + 127, L"%ls\\%ls", wdir, wname); src[MAX_PATH + 127] = 0;
        _snwprintf(dst, MAX_PATH + 95, L"%ls\\%ls", exedir, winst); dst[MAX_PATH + 95] = 0;
        _snwprintf(old, MAX_PATH + 103, L"%ls.old", dst); old[MAX_PATH + 103] = 0;
        (void)DeleteFileW(old);
        if (GetFileAttributesW(dst) != INVALID_FILE_ATTRIBUTES &&
            !MoveFileExW(dst, old, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            set_err(err, errlen, "cannot set the old version aside");
            goto rollback;
        }
        if (!MoveFileExW(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) {
            (void)MoveFileExW(old, dst, MOVEFILE_REPLACE_EXISTING);
            set_err(err, errlen, "cannot put the new version in place");
            goto rollback;
        }
        wcscpy(done_dst[n_done++], dst);
    }
    _snwprintf(dst, MAX_PATH + 95, L"%ls\\Bussola.exe", exedir); dst[MAX_PATH + 95] = 0;
    memset(&si, 0, sizeof(si)); si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    if (!CreateProcessW(dst, NULL, NULL, NULL, FALSE, 0, NULL, exedir, &si, &pi)) {
        set_err(err, errlen, "the new version is installed; start Bussola again");
        return 0;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
rollback:
    while (n_done > 0) {
        n_done--;
        _snwprintf(old, MAX_PATH + 103, L"%ls.old", done_dst[n_done]); old[MAX_PATH + 103] = 0;
        (void)MoveFileExW(old, done_dst[n_done], MOVEFILE_REPLACE_EXISTING);
    }
    return -1;
}

void bs_upd_plat_cleanup(void)
{
    static const wchar_t *const names[] = { L"Bussola.exe.old", L"bussola-cli.exe.old" };
    wchar_t dir[MAX_PATH], p[MAX_PATH + 32];
    unsigned i;
    if (exe_dir(dir, MAX_PATH) != 0) return;
    for (i = 0u; i < 2u; i++) {
        _snwprintf(p, MAX_PATH + 31, L"%ls\\%ls", dir, names[i]); p[MAX_PATH + 31] = 0;
        (void)DeleteFileW(p);          /* fails harmlessly while the old program is still closing */
    }
}

void bs_upd_plat_open_url(const char *url)
{
    wchar_t w[1024];
    if (strncmp(url, "https://", 8u) != 0 || to_w(url, w, 1024) != 0) return;
    (void)ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL);
}
