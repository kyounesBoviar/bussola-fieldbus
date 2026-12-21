/* sys_macos.c - clock, sleep, keyboard poll and identity on macOS.
 * mach_absolute_time() is used for the clock because clock_gettime() only
 * exists from macOS 10.12; this keeps older Intel Macs working. */
#include "../../common/platform/platform.h"

#include <mach/mach_time.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

uint32_t bs_plat_ms(void)
{
    static mach_timebase_info_data_t tb;
    uint64_t t = mach_absolute_time();
    if (tb.denom == 0u) (void)mach_timebase_info(&tb);
    return (uint32_t)((t * tb.numer / tb.denom) / 1000000u);
}

void bs_plat_sleep_ms(uint32_t ms)
{
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000u);
    ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
    (void)nanosleep(&ts, NULL);
}

int bs_plat_key_pressed(void)
{
    struct pollfd p;
    p.fd = STDIN_FILENO; p.events = POLLIN; p.revents = 0;
    if (poll(&p, 1, 0) > 0) {
        char line[256];
        (void)fgets(line, sizeof(line), stdin);
        return 1;
    }
    return 0;
}

const char *bs_plat_os_id(void) { return "macos"; }

void bs_plat_os_version(char *out, size_t n)
{
    char v[64];
    size_t l = sizeof(v);
    if (sysctlbyname("kern.osproductversion", v, &l, NULL, 0) == 0) {
        snprintf(out, n, "macOS %s", v);   /* available from 10.13.4 */
    } else {
        struct utsname u;
        if (uname(&u) == 0) snprintf(out, n, "Darwin %s", u.release);
        else snprintf(out, n, "macOS");
    }
}

const char *bs_plat_arch(void)
{
#if defined(__aarch64__) || defined(__arm64__)
    return "arm64";
#elif defined(__x86_64__)
    return "x86_64";
#else
    return "unknown";
#endif
}

void bs_plat_utc_now(char *out, size_t n)
{
    time_t t = time(NULL);
    struct tm g;
    (void)gmtime_r(&t, &g);
    (void)strftime(out, n, "%Y-%m-%dT%H:%M:%SZ", &g);
}
