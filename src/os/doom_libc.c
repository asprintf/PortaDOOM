#include "doom_os.h"

#if defined(DOOM_IMPLEMENT_PRINT) || defined(DOOM_IMPLEMENT_FILE_IO)
#include <stdio.h>
#endif

#if defined(DOOM_IMPLEMENT_MALLOC) || defined(DOOM_IMPLEMENT_EXIT) || defined(DOOM_IMPLEMENT_GETENV)
#include <stdlib.h>
#endif

#if defined(DOOM_IMPLEMENT_PRINT)
static void doom_print_libc(const char* str)
{
    printf("%s", str);
}
#endif

#if defined(DOOM_IMPLEMENT_MALLOC)
static void* doom_malloc_libc(int size)
{
    return malloc((size_t)size);
}

static void doom_free_libc(void* ptr)
{
    free(ptr);
}
#endif

#if defined(DOOM_IMPLEMENT_FILE_IO)
static void* doom_open_libc(const char* filename, const char* mode)
{
    return fopen(filename, mode);
}

static void doom_close_libc(void* handle)
{
    fclose((FILE*)handle);
}

static int doom_read_libc(void* handle, void* buf, int count)
{
    return (int)fread(buf, 1, (size_t)count, (FILE*)handle);
}

static int doom_write_libc(void* handle, const void* buf, int count)
{
    return (int)fwrite(buf, 1, (size_t)count, (FILE*)handle);
}

static int doom_seek_libc(void* handle, int offset, doom_seek_t origin)
{
    int whence = SEEK_SET;
    if (origin == DOOM_SEEK_CUR) whence = SEEK_CUR;
    else if (origin == DOOM_SEEK_END) whence = SEEK_END;
    return fseek((FILE*)handle, (long)offset, whence);
}

static int doom_tell_libc(void* handle)
{
    return (int)ftell((FILE*)handle);
}

static int doom_eof_libc(void* handle)
{
    return feof((FILE*)handle);
}
#endif

#if defined(DOOM_IMPLEMENT_EXIT)
static void doom_exit_libc(int code)
{
    exit(code);
}
#endif

#if defined(DOOM_IMPLEMENT_GETENV)
static char* doom_getenv_libc(const char* var)
{
    return getenv(var);
}
#endif

void doom_libc_init(void)
{
#if defined(DOOM_IMPLEMENT_PRINT)
    doom_set_print(doom_print_libc);
#endif
#if defined(DOOM_IMPLEMENT_MALLOC)
    doom_set_malloc(doom_malloc_libc, doom_free_libc);
#endif
#if defined(DOOM_IMPLEMENT_FILE_IO)
    doom_set_file_io(doom_open_libc,
                     doom_close_libc,
                     doom_read_libc,
                     doom_write_libc,
                     doom_seek_libc,
                     doom_tell_libc,
                     doom_eof_libc);
#endif
#if defined(DOOM_IMPLEMENT_EXIT)
    doom_set_exit(doom_exit_libc);
#endif
#if defined(DOOM_IMPLEMENT_GETENV)
    doom_set_getenv(doom_getenv_libc);
#endif
}
