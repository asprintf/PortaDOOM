#include "doom_os.h"

#if defined(DOOM_IMPLEMENT_GETTIME)
#include <sys/time.h>

static void doom_gettime_posix(int* sec, int* usec)
{
    struct timeval tp;
    gettimeofday(&tp, 0);
    *sec = (int)tp.tv_sec;
    *usec = (int)tp.tv_usec;
}
#endif

void doom_os_init(void)
{
    doom_libc_init();
#if defined(DOOM_IMPLEMENT_GETTIME)
    doom_set_gettime(doom_gettime_posix);
#endif
}
