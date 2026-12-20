#if !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif
#if !defined(_CRT_NONSTDC_NO_DEPRECATE)
#define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include "doom_os.h"

#if defined(DOOM_IMPLEMENT_GETTIME)
/* Doom's m_swap.h defines SHORT(x) and LONG(x) macros which collide with Win32 headers */
#ifdef SHORT
#undef SHORT
#endif
#ifdef LONG
#undef LONG
#endif
#include <windows.h>

static void doom_gettime_win32(int* sec, int* usec)
{
    SYSTEMTIME system_time;
    FILETIME file_time;
    ULARGE_INTEGER uli;
    /* 100-nanosecond intervals from 1601-01-01 to 1970-01-01: 116444736000000000 */
    ULARGE_INTEGER epoch;

    epoch.LowPart = 0xD53E8000UL;
    epoch.HighPart = 0x019DB1DEUL;

    GetSystemTime(&system_time);
    SystemTimeToFileTime(&system_time, &file_time);
    uli.LowPart = file_time.dwLowDateTime;
    uli.HighPart = file_time.dwHighDateTime;
    uli.QuadPart -= epoch.QuadPart;

    *sec = (int)(uli.QuadPart / 10000000UL);
    *usec = (int)(system_time.wMilliseconds * 1000);
}
#endif

void doom_os_init(void)
{
    doom_libc_init();
#if defined(DOOM_IMPLEMENT_GETTIME)
    doom_set_gettime(doom_gettime_win32);
#endif
}
