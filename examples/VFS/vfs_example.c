/* Zero-OS / in-memory WAD VFS example.
 *
 * Links purely against libdoom.a (no src/os/ objects) or PureDOOM.h without
 * any DOOM_IMPLEMENT_* macros, using a static heap buffer and an in-memory
 * doom_vfs_t implementation.
 */

#if defined(DOOM_EXAMPLE_USE_SINGLE_HEADER)
#define DOOM_IMPLEMENTATION
#include "../../PureDOOM.h"
#else
#include "DOOM/DOOM.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAMEBUFFER_SIZE (320 * 200 * 4)

typedef struct
{
    const unsigned char* data;
    int size;
} mem_wad_t;

typedef struct
{
    doom_file_t base;
    const unsigned char* data;
    int size;
} mem_file_t;

static int is_doom1_wad_path(const char* path)
{
    const char* target = "doom1.wad";
    int plen = 0;
    int tlen = 9;
    int i;

    if (!path)
        return 0;

    while (path[plen] != '\0')
        plen++;

    if (plen < tlen)
        return 0;

    if (plen > tlen && path[plen - tlen - 1] != '/' && path[plen - tlen - 1] != '\\')
        return 0;

    for (i = 0; i < tlen; ++i)
    {
        char c = path[plen - tlen + i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));
        if (c != target[i])
            return 0;
    }
    return 1;
}

static void mem_close(doom_file_t* file)
{
    (void)file;
}

static int mem_read(doom_file_t* file, void* buf, int count, int offset)
{
    mem_file_t* mf = (mem_file_t*)file;
    unsigned char* dst = (unsigned char*)buf;
    int avail;
    int i;

    if (!mf || !mf->data || offset < 0 || offset >= mf->size || count <= 0)
        return 0;

    avail = mf->size - offset;
    if (count > avail)
        count = avail;

    for (i = 0; i < count; ++i)
        dst[i] = mf->data[offset + i];

    return count;
}

static int mem_size(doom_file_t* file)
{
    mem_file_t* mf = (mem_file_t*)file;
    return mf ? mf->size : -1;
}

static const doom_file_ops_t mem_file_ops = {
    1,
    mem_close,
    mem_read,
    0,
    mem_size
};

static int mem_open(doom_vfs_t* vfs, const char* filename, const char* mode, doom_file_t* out_file)
{
    mem_wad_t* wad = (mem_wad_t*)vfs->user_data;
    mem_file_t* mf = (mem_file_t*)out_file;

    if (!wad || !wad->data || !mode || mode[0] != 'r')
        return -1;

    if (!is_doom1_wad_path(filename))
        return -1;

    mf->base.ops = &mem_file_ops;
    mf->data = wad->data;
    mf->size = wad->size;
    return 0;
}

static void mem_gettime(doom_vfs_t* vfs, int* sec, int* usec)
{
    static int tick_usec = 0;
    (void)vfs;
    tick_usec += 30000;
    *sec = tick_usec / 1000000;
    *usec = tick_usec % 1000000;
}

static void mem_print(doom_vfs_t* vfs, const char* str)
{
    (void)vfs;
    fputs(str, stdout);
}

static unsigned char static_heap[16 * 1024 * 1024];

static unsigned char* read_host_file(const char* path, int* out_size)
{
    FILE* f = fopen(path, "rb");
    long sz;
    unsigned char* buf;

    if (!f)
        return 0;
    if (fseek(f, 0, SEEK_END) != 0)
    {
        fclose(f);
        return 0;
    }
    sz = ftell(f);
    if (sz <= 0 || fseek(f, 0, SEEK_SET) != 0)
    {
        fclose(f);
        return 0;
    }
    buf = (unsigned char*)malloc((size_t)sz);
    if (!buf || fread(buf, 1, (size_t)sz, f) != (size_t)sz)
    {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    *out_size = (int)sz;
    return buf;
}

int main(void)
{
    mem_wad_t rom_wad;
    doom_vfs_t vfs;
    const unsigned char* fb;
    unsigned char* expected_fb;
    int expected_size = 0;

    rom_wad.data = read_host_file("doom1.wad", &rom_wad.size);
    if (!rom_wad.data)
    {
        printf("ERROR: Failed to read doom1.wad\n");
        return 1;
    }

    /* 1. Register allocator/heap before doom_init() so doom_open() can allocate file structs. */
    doom_set_heap(static_heap, (int)sizeof(static_heap));

    /* 2. Register custom VFS with in-memory WAD data. */
    memset(&vfs, 0, sizeof(vfs));
    vfs.version = 1;
    vfs.file_struct_size = (int)sizeof(mem_file_t);
    vfs.user_data = &rom_wad;
    vfs.open = mem_open;
    vfs.gettime = mem_gettime;
    vfs.print = mem_print;
    doom_set_vfs(&vfs);

    /* 3. Initialize and run Doom with zero OS/libc callbacks. */
    doom_init(0, 0, 0);
    doom_force_update();
    fb = doom_get_framebuffer(4);

    expected_fb = read_host_file("test_framebuffer.raw", &expected_size);
    if (!expected_fb || expected_size != FRAMEBUFFER_SIZE)
    {
        printf("ERROR: Failed to read test_framebuffer.raw\n");
        free((void*)rom_wad.data);
        free(expected_fb);
        return 2;
    }

    if (memcmp(fb, expected_fb, FRAMEBUFFER_SIZE) != 0)
    {
        printf("ERROR: VFS frames not matching\n");
        free((void*)rom_wad.data);
        free(expected_fb);
        return 3;
    }

    printf("SUCCESS: Zero-OS VFS frames matching\n");
    free((void*)rom_wad.data);
    free(expected_fb);
    return 0;
}
