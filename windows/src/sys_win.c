/* sys_win.c - clock, sleep, keyboard poll and identity on Windows.
 * GetTickCount (all versions) wraps after 49.7 days; the core compares
 * times only by unsigned difference, so the wrap is harmless.
 * The version comes from RtlGetVersion, because GetVersionEx reports 6.2
 * to programs without a manifest on Windows 8.1 and later. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <conio.h>

#include "../../common/platform/platform.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

uint32_t bs_plat_ms(void) { return (uint32_t)GetTickCount(); }

void bs_plat_sleep_ms(uint32_t ms) { Sleep(ms); }

int bs_plat_key_pressed(void)
{
    if (_kbhit()) {
        int c;
        do { c = _getch(); } while (_kbhit() && c != '\r');
        return 1;
    }
    return 0;
}

const char *bs_plat_os_id(void) { return "windows"; }

typedef LONG (WINAPI *rtl_get_version_fn)(OSVERSIONINFOW *);

void bs_plat_os_version(char *out, size_t n)
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    OSVERSIONINFOW v;
    memset(&v, 0, sizeof(v));
    v.dwOSVersionInfoSize = sizeof(v);
    if (ntdll != NULL) {
        FARPROC p = GetProcAddress(ntdll, "RtlGetVersion");
        rtl_get_version_fn f;
        memcpy(&f, &p, sizeof(f)); /* FARPROC to the real signature */
        if (f != NULL && f(&v) == 0) {
            snprintf(out, n, "Windows %lu.%lu build %lu", (unsigned long)v.dwMajorVersion,
                     (unsigned long)v.dwMinorVersion, (unsigned long)v.dwBuildNumber);
            return;
        }
    }
    snprintf(out, n, "Windows");
}

const char *bs_plat_arch(void)
{
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    switch (si.wProcessorArchitecture) {
    case PROCESSOR_ARCHITECTURE_AMD64: return "x86_64";
    case PROCESSOR_ARCHITECTURE_INTEL: return "x86";
#ifdef PROCESSOR_ARCHITECTURE_ARM64
    case PROCESSOR_ARCHITECTURE_ARM64: return "arm64";
#endif
    default: return "unknown";
    }
}

void bs_plat_utc_now(char *out, size_t n)
{
    SYSTEMTIME st;
    GetSystemTime(&st);
    snprintf(out, n, "%04u-%02u-%02uT%02u:%02u:%02uZ", st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, st.wSecond);
}
