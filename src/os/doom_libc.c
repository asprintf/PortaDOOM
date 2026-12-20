#include "doom_os.h"

#if defined(DOOM_IMPLEMENT_PRINT) || defined(DOOM_IMPLEMENT_FILE_IO)
#include <stdio.h>
#endif

#if defined(DOOM_IMPLEMENT_MALLOC) || defined(DOOM_IMPLEMENT_EXIT) || defined(DOOM_IMPLEMENT_GETENV)
#include <stdlib.h>
#endif

#if defined(DOOM_IMPLEMENT_PRINT)
static void doom_print_libc(doom_vfs_t* vfs, const char* str)
{
    (void)vfs;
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
typedef struct
{
    doom_file_t base;
    FILE* fp;
} doom_libc_file_t;

static void doom_close_libc(doom_file_t* file)
{
    doom_libc_file_t* lf = (doom_libc_file_t*)file;
    if (lf->fp)
    {
        fclose(lf->fp);
        lf->fp = 0;
    }
}

static int doom_read_libc(doom_file_t* file, void* buf, int count, int offset)
{
    doom_libc_file_t* lf = (doom_libc_file_t*)file;
    if (!lf->fp) return -1;
    if (fseek(lf->fp, (long)offset, SEEK_SET) != 0) return -1;
    return (int)fread(buf, 1, (size_t)count, lf->fp);
}

static int doom_write_libc(doom_file_t* file, const void* buf, int count, int offset)
{
    doom_libc_file_t* lf = (doom_libc_file_t*)file;
    if (!lf->fp) return -1;
    if (fseek(lf->fp, (long)offset, SEEK_SET) != 0) return -1;
    return (int)fwrite(buf, 1, (size_t)count, lf->fp);
}

static int doom_size_libc(doom_file_t* file)
{
    doom_libc_file_t* lf = (doom_libc_file_t*)file;
    long sz;
    if (!lf->fp) return -1;
    if (fseek(lf->fp, 0, SEEK_END) != 0) return -1;
    sz = ftell(lf->fp);
    return (int)sz;
}

static const doom_file_ops_t doom_libc_file_ops = {
    1,
    doom_close_libc,
    doom_read_libc,
    doom_write_libc,
    doom_size_libc
};

static int doom_open_libc(doom_vfs_t* vfs, const char* filename, const char* mode, doom_file_t* out_file)
{
    doom_libc_file_t* lf = (doom_libc_file_t*)out_file;
    FILE* fp;
    (void)vfs;
    fp = fopen(filename, mode);
    if (!fp) return -1;
    lf->base.ops = &doom_libc_file_ops;
    lf->fp = fp;
    return 0;
}
#endif

#if defined(DOOM_IMPLEMENT_EXIT)
static void doom_exit_libc(doom_vfs_t* vfs, int code)
{
    (void)vfs;
    exit(code);
}
#endif

#if defined(DOOM_IMPLEMENT_GETENV)
static char* doom_getenv_libc(doom_vfs_t* vfs, const char* var)
{
    (void)vfs;
    return getenv(var);
}
#endif

void doom_libc_init(void)
{
    doom_vfs_t vfs = { 0 };
    vfs.version = 1;
#if defined(DOOM_IMPLEMENT_FILE_IO)
    vfs.file_struct_size = (int)sizeof(doom_libc_file_t);
    vfs.open = doom_open_libc;
#endif
#if defined(DOOM_IMPLEMENT_PRINT)
    vfs.print = doom_print_libc;
#endif
#if defined(DOOM_IMPLEMENT_EXIT)
    vfs.exit = doom_exit_libc;
#endif
#if defined(DOOM_IMPLEMENT_GETENV)
    vfs.getenv = doom_getenv_libc;
#endif
    doom_set_vfs(&vfs);
#if defined(DOOM_IMPLEMENT_MALLOC)
    doom_set_malloc(doom_malloc_libc, doom_free_libc);
#endif
}
