/* Stability and low-memory verification suite for PortaDOOM.
 *
 * Modes:
 *   demo-lowmem   2.5 MB static heap + 1.75 MB zone, 3500 demo frames (8-bit FB)
 *   gameplay-vfs  3.0 MB static heap + 2.0 MB zone, E1M1 input/RGB/RGBA/save/load/quit
 *   oom-guard     256 KB static heap verifies clean doom_exit(-1) on OOM
 */

#if defined(DOOM_EXAMPLE_USE_SINGLE_HEADER)
#define DOOM_IMPLEMENTATION
#include "../../PureDOOM.h"
#else
#include "DOOM/DOOM.h"
#endif

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FB_PIXELS (320 * 200)
#define MAX_RAM_FILES 8
#define MAX_RAM_FILE_SIZE (256 * 1024)

typedef struct
{
    char name[64];
    unsigned char* data;
    int size;
    int capacity;
    int readonly;
    int used;
} ram_slot_t;

typedef struct
{
    ram_slot_t slots[MAX_RAM_FILES];
} ram_fs_t;

typedef struct
{
    doom_file_t base;
    ram_slot_t* slot;
} ram_file_t;

static unsigned char static_heap[3072 * 1024];
static unsigned char ram_rw_bufs[MAX_RAM_FILES][MAX_RAM_FILE_SIZE];
static jmp_buf oom_jmp;
static int oom_exit_code = 0;

static const char* base_filename(const char* path)
{
    const char* p = path;
    const char* last = path;
    if (!path) return "";
    while (*p)
    {
        if (*p == '/' || *p == '\\')
            last = p + 1;
        ++p;
    }
    return last;
}

static int ascii_strcasecmp(const char* a, const char* b)
{
    while (*a && *b)
    {
        char ca = *a;
        char cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + ('a' - 'A'));
        if (ca != cb) return (int)(unsigned char)ca - (int)(unsigned char)cb;
        ++a;
        ++b;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

static void ram_close(doom_file_t* file)
{
    (void)file;
}

static int ram_read(doom_file_t* file, void* buf, int count, int offset)
{
    ram_file_t* rf = (ram_file_t*)file;
    int avail;
    if (!rf || !rf->slot || offset < 0 || offset >= rf->slot->size || count <= 0)
        return 0;
    avail = rf->slot->size - offset;
    if (count > avail) count = avail;
    memcpy(buf, rf->slot->data + offset, (size_t)count);
    return count;
}

static int ram_write(doom_file_t* file, const void* buf, int count, int offset)
{
    ram_file_t* rf = (ram_file_t*)file;
    int end;
    if (!rf || !rf->slot || rf->slot->readonly || offset < 0 || count < 0)
        return -1;
    end = offset + count;
    if (end > rf->slot->capacity)
        return -1;
    memcpy(rf->slot->data + offset, buf, (size_t)count);
    if (end > rf->slot->size)
        rf->slot->size = end;
    return count;
}

static int ram_size(doom_file_t* file)
{
    ram_file_t* rf = (ram_file_t*)file;
    return (rf && rf->slot) ? rf->slot->size : -1;
}

static const doom_file_ops_t ram_file_ops = {
    1,
    ram_close,
    ram_read,
    ram_write,
    ram_size
};

static int ram_open(doom_vfs_t* vfs, const char* filename, const char* mode, doom_file_t* out_file)
{
    ram_fs_t* fs = (ram_fs_t*)vfs->user_data;
    ram_file_t* rf = (ram_file_t*)out_file;
    const char* name = base_filename(filename);
    int is_write = (mode && (mode[0] == 'w' || mode[0] == 'a'));
    int i;
    ram_slot_t* found = 0;

    if (!fs || !name[0])
        return -1;

    for (i = 0; i < MAX_RAM_FILES; ++i)
    {
        if (fs->slots[i].used && ascii_strcasecmp(fs->slots[i].name, name) == 0)
        {
            found = &fs->slots[i];
            break;
        }
    }

    if (is_write)
    {
        if (found && found->readonly)
            return -1;
        if (!found)
        {
            for (i = 0; i < MAX_RAM_FILES; ++i)
            {
                if (!fs->slots[i].used)
                {
                    found = &fs->slots[i];
                    found->used = 1;
                    found->readonly = 0;
                    found->data = ram_rw_bufs[i];
                    found->capacity = MAX_RAM_FILE_SIZE;
                    found->size = 0;
                    strncpy(found->name, name, sizeof(found->name) - 1);
                    found->name[sizeof(found->name) - 1] = '\0';
                    break;
                }
            }
        }
        if (!found)
            return -1;
        if (mode[0] == 'w')
            found->size = 0;
    }
    else if (!found)
    {
        return -1;
    }

    rf->base.ops = &ram_file_ops;
    rf->slot = found;
    return 0;
}

static void ram_gettime(doom_vfs_t* vfs, int* sec, int* usec)
{
    static int tick_usec = 0;
    (void)vfs;
    tick_usec += 30000;
    *sec = tick_usec / 1000000;
    *usec = tick_usec % 1000000;
}

static void ram_print(doom_vfs_t* vfs, const char* str)
{
    (void)vfs;
    (void)str;
}

static unsigned char* read_host_wad(const char* path, int* out_size)
{
    FILE* f = fopen(path, "rb");
    long sz;
    unsigned char* buf;

    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    sz = ftell(f);
    if (sz <= 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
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

static void init_ram_fs(ram_fs_t* fs, const unsigned char* wad_data, int wad_size)
{
    memset(fs, 0, sizeof(*fs));
    fs->slots[0].used = 1;
    fs->slots[0].readonly = 1;
    fs->slots[0].data = (unsigned char*)wad_data;
    fs->slots[0].size = wad_size;
    fs->slots[0].capacity = wad_size;
    strcpy(fs->slots[0].name, "doom1.wad");
}

static void setup_vfs(doom_vfs_t* vfs, ram_fs_t* fs)
{
    memset(vfs, 0, sizeof(*vfs));
    vfs->version = 1;
    vfs->file_struct_size = (int)sizeof(ram_file_t);
    vfs->user_data = fs;
    vfs->open = ram_open;
    vfs->gettime = ram_gettime;
    vfs->print = ram_print;
    doom_set_vfs(vfs);
}

static ram_slot_t* find_ram_slot(ram_fs_t* fs, const char* name)
{
    int i;
    for (i = 0; i < MAX_RAM_FILES; ++i)
    {
        if (fs->slots[i].used && ascii_strcasecmp(fs->slots[i].name, name) == 0)
            return &fs->slots[i];
    }
    return 0;
}

static void step_frames(int n)
{
    int i;
    for (i = 0; i < n; ++i)
    {
        doom_force_update();
        doom_get_sound_buffer();
        while (doom_tick_midi() != 0) {}
    }
}

static void tap_key(doom_key_t key, int hold_frames)
{
    doom_key_down(key);
    step_frames(hold_frames);
    doom_key_up(key);
    step_frames(2);
}

static void fail_exit_trap(int code)
{
    printf("ERROR: Unexpected doom_exit(%d)\n", code);
    exit(1);
}

static void oom_exit_trap(int code)
{
    oom_exit_code = code;
    longjmp(oom_jmp, 1);
}

static int run_demo_lowmem(void)
{
    unsigned char* wad_data;
    int wad_size = 0;
    ram_fs_t fs;
    doom_vfs_t vfs;
    int f;
    const unsigned char* fb = 0;
    int saw_non_zero = 0;

    wad_data = read_host_wad("doom1.wad", &wad_size);
    if (!wad_data)
    {
        printf("ERROR: Failed to read doom1.wad\n");
        return 1;
    }

    init_ram_fs(&fs, wad_data, wad_size);
    doom_set_heap(static_heap, 2560 * 1024);
    doom_set_zone_size(1792 * 1024);
    setup_vfs(&vfs, &fs);
    doom_set_exit(fail_exit_trap);

    doom_init(0, 0, 0);

    for (f = 0; f < 3500; ++f)
    {
        if (!doom_force_update())
        {
            printf("ERROR: Unexpected quit during demo-lowmem at frame %d\n", f);
            free(wad_data);
            return 2;
        }
        if (!doom_get_sound_buffer())
        {
            printf("ERROR: NULL sound buffer\n");
            free(wad_data);
            return 3;
        }
        while (doom_tick_midi() != 0) {}
        fb = doom_get_framebuffer(1);
        if (!fb)
        {
            printf("ERROR: NULL 8-bit framebuffer\n");
            free(wad_data);
            return 4;
        }
    }

    for (f = 0; f < FB_PIXELS; ++f)
    {
        if (fb[f] != fb[0])
        {
            saw_non_zero = 1;
            break;
        }
    }
    if (!saw_non_zero)
    {
        printf("ERROR: Blank 8-bit framebuffer\n");
        free(wad_data);
        return 5;
    }

    printf("SUCCESS: demo-lowmem (2560 KB heap, 1792 KB zone, 3500 frames)\n");
    free(wad_data);
    return 0;
}

static int run_gameplay_vfs(void)
{
    unsigned char* wad_data;
    int wad_size = 0;
    ram_fs_t fs;
    doom_vfs_t vfs;
    char* argv_warp[4];
    const unsigned char* fb1;
    const unsigned char* fb3;
    const unsigned char* fb4;
    unsigned char saved_fb3[FB_PIXELS * 3];
    ram_slot_t* save_slot;
    ram_slot_t* cfg_slot;
    int i;
    int quit_frames;

    wad_data = read_host_wad("doom1.wad", &wad_size);
    if (!wad_data)
    {
        printf("ERROR: Failed to read doom1.wad\n");
        return 1;
    }

    init_ram_fs(&fs, wad_data, wad_size);
    doom_set_heap(static_heap, 3072 * 1024);
    doom_set_zone_size(2048 * 1024);
    setup_vfs(&vfs, &fs);

    argv_warp[0] = "pd_stability_tests";
    argv_warp[1] = "-warp";
    argv_warp[2] = "1";
    argv_warp[3] = "1";
    doom_init(4, argv_warp, DOOM_FLAG_MENU_DARKEN_BG);

    /* Let level initialize and screen wipe finish */
    step_frames(50);

    /* Exercise keyboard, mouse movement, mouse buttons, and automap */
    doom_key_down(DOOM_KEY_UP_ARROW);
    doom_key_down(DOOM_KEY_CTRL);
    step_frames(20);
    doom_key_up(DOOM_KEY_CTRL);
    doom_key_up(DOOM_KEY_UP_ARROW);

    doom_mouse_move(12, 4);
    doom_button_down(DOOM_LEFT_BUTTON);
    step_frames(5);
    doom_button_up(DOOM_LEFT_BUTTON);

    tap_key(DOOM_KEY_TAB, 2);
    step_frames(10);
    tap_key(DOOM_KEY_TAB, 2);
    step_frames(10);

    /* Verify invalid channel returns NULL, and RGB/RGBA match pixel-for-pixel */
    if (doom_get_framebuffer(2) != 0)
    {
        printf("ERROR: Expected NULL for invalid framebuffer channel\n");
        free(wad_data);
        return 2;
    }
    fb1 = doom_get_framebuffer(1);
    fb3 = doom_get_framebuffer(3);
    if (!fb1 || !fb3)
    {
        printf("ERROR: Missing framebuffer 1 or 3\n");
        free(wad_data);
        return 3;
    }
    memcpy(saved_fb3, fb3, sizeof(saved_fb3));
    fb4 = doom_get_framebuffer(4);
    if (!fb4)
    {
        printf("ERROR: Missing framebuffer 4\n");
        free(wad_data);
        return 4;
    }
    for (i = 0; i < FB_PIXELS; ++i)
    {
        if (saved_fb3[i * 3 + 0] != fb4[i * 4 + 0] ||
            saved_fb3[i * 3 + 1] != fb4[i * 4 + 1] ||
            saved_fb3[i * 3 + 2] != fb4[i * 4 + 2] ||
            fb4[i * 4 + 3] != 255)
        {
            printf("ERROR: RGB/RGBA framebuffer mismatch at pixel %d\n", i);
            free(wad_data);
            return 5;
        }
    }

    /* Save game to slot 0 via F2 -> Enter -> "test" -> Enter */
    tap_key(DOOM_KEY_F2, 2);
    tap_key(DOOM_KEY_ENTER, 2);
    tap_key(DOOM_KEY_T, 2);
    tap_key(DOOM_KEY_E, 2);
    tap_key(DOOM_KEY_S, 2);
    tap_key(DOOM_KEY_T, 2);
    tap_key(DOOM_KEY_ENTER, 2);
    step_frames(15);

    save_slot = find_ram_slot(&fs, "doomsav0.dsg");
    if (!save_slot || save_slot->size <= 0)
    {
        printf("ERROR: Savegame was not written to RAM VFS\n");
        free(wad_data);
        return 6;
    }

    /* Load saved game back via F3 -> Enter */
    step_frames(15);
    tap_key(DOOM_KEY_F3, 2);
    tap_key(DOOM_KEY_ENTER, 2);
    step_frames(20);

    /* Trigger clean quit via F10 -> Y and verify return-to-caller contract */
    tap_key(DOOM_KEY_F10, 2);
    doom_key_down(DOOM_KEY_Y);
    quit_frames = 0;
    while (doom_force_update() && quit_frames < 30)
        ++quit_frames;
    doom_key_up(DOOM_KEY_Y);

    if (doom_force_update() != 0 || doom_update() != 0 || doom_get_exit_code() != 0)
    {
        printf("ERROR: Clean quit contract failed (exit_code=%d)\n", doom_get_exit_code());
        free(wad_data);
        return 7;
    }

    cfg_slot = find_ram_slot(&fs, ".doomrc");
    if (!cfg_slot || cfg_slot->size <= 0)
    {
        printf("ERROR: .doomrc was not saved on quit\n");
        free(wad_data);
        return 8;
    }

    printf("SUCCESS: gameplay-vfs (save=%d B, cfg=%d B, quit in %d frames)\n",
           save_slot->size, cfg_slot->size, quit_frames);
    free(wad_data);
    return 0;
}

static int run_oom_guard(void)
{
    unsigned char* wad_data;
    int wad_size = 0;
    ram_fs_t fs;
    doom_vfs_t vfs;

    wad_data = read_host_wad("doom1.wad", &wad_size);
    if (!wad_data)
    {
        printf("ERROR: Failed to read doom1.wad\n");
        return 1;
    }

    init_ram_fs(&fs, wad_data, wad_size);
    doom_set_heap(static_heap, 256 * 1024);
    doom_set_zone_size(192 * 1024);
    setup_vfs(&vfs, &fs);
    doom_set_exit(oom_exit_trap);

    if (setjmp(oom_jmp) == 0)
    {
        doom_init(0, 0, 0);
        printf("ERROR: Expected OOM exit with 256 KB heap\n");
        free(wad_data);
        return 2;
    }

    if (oom_exit_code != -1 || doom_get_exit_code() != -1)
    {
        printf("ERROR: Unexpected OOM exit code %d\n", oom_exit_code);
        free(wad_data);
        return 3;
    }

    printf("SUCCESS: oom-guard cleanly exited with code %d\n", oom_exit_code);
    free(wad_data);
    return 0;
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        printf("Usage: %s <demo-lowmem|gameplay-vfs|oom-guard>\n", argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "demo-lowmem") == 0)
        return run_demo_lowmem();
    if (strcmp(argv[1], "gameplay-vfs") == 0)
        return run_gameplay_vfs();
    if (strcmp(argv[1], "oom-guard") == 0)
        return run_oom_guard();

    printf("Unknown mode: %s\n", argv[1]);
    return 1;
}
