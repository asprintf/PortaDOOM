#include "DOOM.h"

#include "d_main.h"
#include "doomdef.h"
#include "doomtype.h"
#include "i_system.h"
#include "m_argv.h"
#include "m_misc.h"


extern byte* screens[5];
extern unsigned char screen_palette[256 * 3];
extern doom_boolean is_wiping_screen;
extern default_t defaults[];
extern int numdefaults;
extern signed short mixbuffer[2048];


static unsigned char* screen_buffer = 0;
static unsigned char* final_screen_buffer = 0;
static int last_update_time = 0;
static int button_states[3] = { 0 };
static char itoa_buf[20];


char error_buf[260];
int doom_flags = 0;
doom_malloc_fn doom_malloc = 0;
doom_free_fn doom_free = 0;

static doom_vfs_t active_vfs = { 0 };

static doom_print_fn legacy_print = 0;
static doom_open_fn legacy_open = 0;
static doom_close_fn legacy_close = 0;
static doom_read_fn legacy_read = 0;
static doom_write_fn legacy_write = 0;
static doom_seek_fn legacy_seek = 0;
static doom_tell_fn legacy_tell = 0;
static doom_eof_fn legacy_eof = 0;
static doom_gettime_fn legacy_gettime_cb = 0;
static doom_exit_fn legacy_exit_cb = 0;
static doom_getenv_fn legacy_getenv_cb = 0;
static int doom_exited = 0;
static int doom_exit_code = 0;


void D_DoomLoop(void);
void D_UpdateWipe(void);
void I_UpdateSound(void);
unsigned long I_TickSong(void);


static void* doom_malloc_noop(int size) { (void)size; return 0; }
static void doom_free_noop(void* ptr) { (void)ptr; }

static int doom_vfs_open_noop(doom_vfs_t* vfs, const char* filename, const char* mode, doom_file_t* out_file)
{
    (void)vfs; (void)filename; (void)mode; (void)out_file;
    return -1;
}

static void doom_vfs_gettime_noop(doom_vfs_t* vfs, int* sec, int* usec)
{
    (void)vfs;
    *sec = 0;
    *usec = 0;
}

static void doom_vfs_print_noop(doom_vfs_t* vfs, const char* str)
{
    (void)vfs; (void)str;
}

static char* doom_vfs_getenv_noop(doom_vfs_t* vfs, const char* var)
{
    (void)vfs; (void)var;
    return 0;
}

static void doom_vfs_exit_noop(doom_vfs_t* vfs, int code)
{
    (void)vfs; (void)code;
}

static void doom_vfs_ensure_defaults(void)
{
    if (active_vfs.file_struct_size < (int)sizeof(doom_file_t))
        active_vfs.file_struct_size = (int)sizeof(doom_file_t);
    if (!active_vfs.open) active_vfs.open = doom_vfs_open_noop;
    if (!active_vfs.gettime) active_vfs.gettime = doom_vfs_gettime_noop;
    if (!active_vfs.print) active_vfs.print = doom_vfs_print_noop;
    if (!active_vfs.getenv) active_vfs.getenv = doom_vfs_getenv_noop;
    if (!active_vfs.exit) active_vfs.exit = doom_vfs_exit_noop;
}

typedef struct
{
    doom_file_t base;
    void* handle;
} doom_legacy_file_t;

static void legacy_file_close(doom_file_t* file)
{
    doom_legacy_file_t* lf = (doom_legacy_file_t*)file;
    if (legacy_close && lf->handle) legacy_close(lf->handle);
}

static int legacy_file_read(doom_file_t* file, void* buf, int count, int offset)
{
    doom_legacy_file_t* lf = (doom_legacy_file_t*)file;
    if (!legacy_read || !lf->handle) return -1;
    if (legacy_seek) legacy_seek(lf->handle, offset, DOOM_SEEK_SET);
    return legacy_read(lf->handle, buf, count);
}

static int legacy_file_write(doom_file_t* file, const void* buf, int count, int offset)
{
    doom_legacy_file_t* lf = (doom_legacy_file_t*)file;
    if (!legacy_write || !lf->handle) return -1;
    if (legacy_seek) legacy_seek(lf->handle, offset, DOOM_SEEK_SET);
    return legacy_write(lf->handle, buf, count);
}

static int legacy_file_size(doom_file_t* file)
{
    doom_legacy_file_t* lf = (doom_legacy_file_t*)file;
    int sz;
    if (!legacy_seek || !legacy_tell || !lf->handle) return -1;
    legacy_seek(lf->handle, 0, DOOM_SEEK_END);
    sz = legacy_tell(lf->handle);
    legacy_seek(lf->handle, 0, DOOM_SEEK_SET);
    return sz;
}

static const doom_file_ops_t legacy_file_ops = {
    1,
    legacy_file_close,
    legacy_file_read,
    legacy_file_write,
    legacy_file_size
};

static int legacy_open_bridge(doom_vfs_t* vfs, const char* filename, const char* mode, doom_file_t* out_file)
{
    void* h;
    doom_legacy_file_t* lf = (doom_legacy_file_t*)out_file;
    (void)vfs;
    if (!legacy_open) return -1;
    h = legacy_open(filename, mode);
    if (!h) return -1;
    lf->base.ops = &legacy_file_ops;
    lf->handle = h;
    return 0;
}

static void legacy_print_bridge(doom_vfs_t* vfs, const char* str)
{
    (void)vfs;
    if (legacy_print) legacy_print(str);
}

static void legacy_gettime_bridge(doom_vfs_t* vfs, int* sec, int* usec)
{
    (void)vfs;
    if (legacy_gettime_cb) legacy_gettime_cb(sec, usec);
}

static void legacy_exit_bridge(doom_vfs_t* vfs, int code)
{
    (void)vfs;
    if (legacy_exit_cb) legacy_exit_cb(code);
}

static char* legacy_getenv_bridge(doom_vfs_t* vfs, const char* var)
{
    (void)vfs;
    return legacy_getenv_cb ? legacy_getenv_cb(var) : 0;
}

typedef struct
{
    int pos;
    void* align_pad;
} doom_file_hdr_t;

void doom_print(const char* str)
{
    doom_vfs_ensure_defaults();
    active_vfs.print(&active_vfs, str);
}

void doom_gettime(int* sec, int* usec)
{
    doom_vfs_ensure_defaults();
    active_vfs.gettime(&active_vfs, sec, usec);
}

void doom_exit(int code)
{
    doom_exited = 1;
    doom_exit_code = code;
    doom_vfs_ensure_defaults();
    active_vfs.exit(&active_vfs, code);
}

char* doom_getenv(const char* var)
{
    doom_vfs_ensure_defaults();
    return active_vfs.getenv(&active_vfs, var);
}

void* doom_open(const char* filename, const char* mode)
{
    doom_file_hdr_t* hdr;
    doom_file_t* file;
    doom_vfs_ensure_defaults();
    if (!doom_malloc) return 0;
    hdr = (doom_file_hdr_t*)doom_malloc((int)sizeof(doom_file_hdr_t) + active_vfs.file_struct_size);
    if (!hdr) return 0;
    file = (doom_file_t*)(hdr + 1);
    file->ops = 0;
    if (active_vfs.open(&active_vfs, filename, mode, file) != 0 || !file->ops)
    {
        doom_free(hdr);
        return 0;
    }
    hdr->pos = 0;
    return hdr;
}

void doom_close(void* handle)
{
    doom_file_hdr_t* hdr = (doom_file_hdr_t*)handle;
    doom_file_t* file;
    if (!hdr) return;
    file = (doom_file_t*)(hdr + 1);
    if (file->ops && file->ops->close) file->ops->close(file);
    doom_free(hdr);
}

int doom_read_at(void* handle, void* buf, int count, int offset)
{
    doom_file_hdr_t* hdr = (doom_file_hdr_t*)handle;
    doom_file_t* file;
    if (!hdr) return -1;
    file = (doom_file_t*)(hdr + 1);
    if (!file->ops || !file->ops->read) return -1;
    return file->ops->read(file, buf, count, offset);
}

int doom_read(void* handle, void* buf, int count)
{
    doom_file_hdr_t* hdr = (doom_file_hdr_t*)handle;
    int n = doom_read_at(handle, buf, count, hdr ? hdr->pos : 0);
    if (hdr && n > 0) hdr->pos += n;
    return n;
}

int doom_write(void* handle, const void* buf, int count)
{
    doom_file_hdr_t* hdr = (doom_file_hdr_t*)handle;
    doom_file_t* file;
    int n;
    if (!hdr) return -1;
    file = (doom_file_t*)(hdr + 1);
    if (!file->ops || !file->ops->write) return -1;
    n = file->ops->write(file, buf, count, hdr->pos);
    if (n > 0) hdr->pos += n;
    return n;
}

int doom_file_size(void* handle)
{
    doom_file_hdr_t* hdr = (doom_file_hdr_t*)handle;
    doom_file_t* file;
    if (!hdr) return -1;
    file = (doom_file_t*)(hdr + 1);
    if (!file->ops || !file->ops->size) return -1;
    return file->ops->size(file);
}


void doom_memset(void* ptr, int value, int num)
{
    unsigned char* p = ptr;
    int i;
    for (i = 0; i < num; ++i, ++p)
    {
        *p = (unsigned char)value;
    }
}


void* doom_memcpy(void* destination, const void* source, int num)
{
    unsigned char* dst = destination;
    const unsigned char* src = source;
    int i;

    for (i = 0; i < num; ++i, ++dst, ++src)
    {
        *dst = *src;
    }

    return destination;
}


int doom_strlen(const char* str)
{
    int len = 0;
    while (*str++) ++len;
    return len;
}


char* doom_concat(char* dst, const char* src)
{
    char* ret = dst;
    dst += doom_strlen(dst);

    while (*src) *dst++ = *src++;
    *dst = *src; /* \0 */

    return ret;
}


char* doom_strcpy(char* dst, const char* src)
{
    char* ret = dst;

    while (*src) *dst++ = *src++;
    *dst = *src; /* \0 */

    return ret;
}


char* doom_strncpy(char* dst, const char* src, int num)
{
    int i = 0;

    for (; i < num; ++i)
    {
        if (!src[i]) break;
        dst[i] = src[i];
    }

    while (i < num) dst[i++] = '\0';

    return dst;
}


int doom_strcmp(const char* str1, const char* str2)
{
    int ret = 0;

    while (!(ret = *(unsigned char*)str1 - *(unsigned char*) str2) && *str1)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_strncmp(const char* str1, const char* str2, int n)
{
    int ret = 0;
    int count = 1;

    while (!(ret = *(unsigned char*)str1 - *(unsigned char*) str2) && *str1 && count++ < n)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_toupper(int c)
{
    if (c >= 'a' && c <= 'z') return c - 'a' + 'A';
    return c;
}


int doom_strcasecmp(const char* str1, const char* str2)
{
    int ret = 0;

    while (!(ret = doom_toupper(*(unsigned char*)str1) - doom_toupper(*(unsigned char*)str2)) && *str1)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_strncasecmp(const char* str1, const char* str2, int n)
{
    int ret = 0;
    int count = 1;

    while (!(ret = doom_toupper(*(unsigned char*)str1) - doom_toupper(*(unsigned char*)str2)) && *str1 && count++ < n)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_atoi(const char* str)
{
    int i = 0;
    int c;

    while ((c = *str++) != 0)
    {
        i *= 10;
        i += c - '0';
    }

    return i;
}


int doom_atox(const char* str)
{
    int i = 0;
    int c;

    while ((c = *str++) != 0)
    {
        i *= 16;
        if (c >= '0' && c <= '9')
            i += c - '0';
        else
            i += c - 'A' + 10;
    }

    return i;
}


const char* doom_itoa(int k, int radix)
{
    int i = k < 0 ? -k : k;
    if (i == 0)
    {
        itoa_buf[0] = '0';
        itoa_buf[1] = '\0';
        return itoa_buf;
    }

    {
        int idx = k < 0 ? 1 : 0;
        int j = i;
        while (j)
        {
            j /= radix;
            idx++;
        }
        itoa_buf[idx] = '\0';

        if (radix == 10)
        {
            while (i)
            {
                itoa_buf[--idx] = '0' + (i % 10);
                i /= 10;
            }
        }
        else
        {
            while (i)
            {
                int k = (i & 0xF);
                if (k >= 10)
                    itoa_buf[--idx] = 'A' + ((i & 0xF) - 10);
                else
                    itoa_buf[--idx] = '0' + (i & 0xF);
                i >>= 4;
            }
        }
    }

    if (k < 0) itoa_buf[0] = '-';

    return itoa_buf;
}


const char* doom_ctoa(char c)
{
    itoa_buf[0] = c;
    itoa_buf[1] = '\0';
    return itoa_buf;
}


const char* doom_ptoa(void* p)
{
    int idx = 0;
    unsigned long i = (unsigned long)p;

    itoa_buf[idx++] = '0';
    itoa_buf[idx++] = 'x';

    while (i)
    {
        int k = (i & 0xF);
        if (k >= 10)
            itoa_buf[idx++] = 'A' + ((i & 0xF) - 10);
        else
            itoa_buf[idx++] = '0' + (i & 0xF);
        i >>= 4;
    }

    itoa_buf[idx] = '\0';
    return itoa_buf;
}


#define DOOM_FMT_LEFT  1
#define DOOM_FMT_PLUS  2
#define DOOM_FMT_SPACE 4
#define DOOM_FMT_ALT   8
#define DOOM_FMT_ZERO  16

typedef struct
{
    char* buf;
    int size;
    int pos;
} doom_fmt_out_t;

static void doom_fmt_putc(doom_fmt_out_t* out, char c)
{
    if (out->buf && out->pos < out->size - 1)
    {
        out->buf[out->pos] = c;
    }
    out->pos++;
}

static void doom_fmt_pad(doom_fmt_out_t* out, char c, int count)
{
    while (count-- > 0)
    {
        doom_fmt_putc(out, c);
    }
}

static void doom_fmt_uint(doom_fmt_out_t* out, size_t val, int base, int upper,
                          int is_neg, int flags, int width, int prec)
{
    char tmp[64];
    const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    char sign = 0;
    const char* prefix = "";
    int prefix_len = 0;
    int zeros = 0;
    int pad = 0;

    if (is_neg)
    {
        sign = '-';
    }
    else if (flags & DOOM_FMT_PLUS)
    {
        sign = '+';
    }
    else if (flags & DOOM_FMT_SPACE)
    {
        sign = ' ';
    }

    if ((flags & DOOM_FMT_ALT) && (val != 0 || base == 16))
    {
        if (base == 16)
        {
            prefix = upper ? "0X" : "0x";
            prefix_len = 2;
        }
        else if (base == 8 && val != 0)
        {
            prefix = "0";
            prefix_len = 1;
        }
    }

    if (val == 0)
    {
        if (prec != 0) tmp[n++] = '0';
    }
    else
    {
        while (val != 0)
        {
            tmp[n++] = digits[val % (size_t)base];
            val /= (size_t)base;
        }
    }

    if (prec > n)
    {
        zeros = prec - n;
    }

    {
        int body_len = (sign ? 1 : 0) + prefix_len + zeros + n;
        if (width > body_len)
        {
            pad = width - body_len;
        }
    }

    if (!(flags & DOOM_FMT_LEFT) && !(flags & DOOM_FMT_ZERO))
    {
        doom_fmt_pad(out, ' ', pad);
    }

    if (sign) doom_fmt_putc(out, sign);
    while (*prefix) doom_fmt_putc(out, *prefix++);

    if (!(flags & DOOM_FMT_LEFT) && (flags & DOOM_FMT_ZERO))
    {
        doom_fmt_pad(out, '0', pad);
    }

    doom_fmt_pad(out, '0', zeros);
    while (n > 0) doom_fmt_putc(out, tmp[--n]);

    if (flags & DOOM_FMT_LEFT)
    {
        doom_fmt_pad(out, ' ', pad);
    }
}

int doom_vsnprintf(char* buf, int size, const char* fmt, va_list ap)
{
    doom_fmt_out_t out;
    out.buf = buf;
    out.size = size;
    out.pos = 0;

    if (!fmt)
    {
        if (buf && size > 0) buf[0] = '\0';
        return 0;
    }

    while (*fmt)
    {
        int flags = 0;
        int width = 0;
        int prec = -1;
        int is_long = 0;
        char spec;

        if (*fmt != '%')
        {
            doom_fmt_putc(&out, *fmt++);
            continue;
        }
        fmt++;

        /* Flags */
        for (;;)
        {
            if (*fmt == '-') flags |= DOOM_FMT_LEFT;
            else if (*fmt == '+') flags |= DOOM_FMT_PLUS;
            else if (*fmt == ' ') flags |= DOOM_FMT_SPACE;
            else if (*fmt == '#') flags |= DOOM_FMT_ALT;
            else if (*fmt == '0') flags |= DOOM_FMT_ZERO;
            else break;
            fmt++;
        }

        /* Width */
        if (*fmt == '*')
        {
            fmt++;
            width = va_arg(ap, int);
            if (width < 0)
            {
                flags |= DOOM_FMT_LEFT;
                width = -width;
            }
        }
        else
        {
            while (*fmt >= '0' && *fmt <= '9')
            {
                width = width * 10 + (*fmt - '0');
                fmt++;
            }
        }

        /* Precision */
        if (*fmt == '.')
        {
            fmt++;
            if (*fmt == '*')
            {
                fmt++;
                prec = va_arg(ap, int);
            }
            else
            {
                prec = 0;
                while (*fmt >= '0' && *fmt <= '9')
                {
                    prec = prec * 10 + (*fmt - '0');
                    fmt++;
                }
            }
        }

        /* Length modifier */
        if (*fmt == 'l')
        {
            is_long = 1;
            fmt++;
        }

        spec = *fmt;
        if (!spec) break;
        fmt++;

        if (prec >= 0 || (flags & DOOM_FMT_LEFT))
        {
            flags &= ~DOOM_FMT_ZERO;
        }

        switch (spec)
        {
            case 'd':
            case 'i':
            {
                long v = is_long ? va_arg(ap, long) : (long)va_arg(ap, int);
                int is_neg = v < 0;
                size_t mag = is_neg ? ((size_t)(-(v + 1)) + (size_t)1) : (size_t)v;
                doom_fmt_uint(&out, mag, 10, 0, is_neg, flags, width, prec);
                break;
            }
            case 'u':
            {
                unsigned long v = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned int);
                doom_fmt_uint(&out, (size_t)v, 10, 0, 0, flags & ~(DOOM_FMT_PLUS | DOOM_FMT_SPACE), width, prec);
                break;
            }
            case 'x':
            case 'X':
            {
                unsigned long v = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned int);
                doom_fmt_uint(&out, (size_t)v, 16, spec == 'X', 0, flags & ~(DOOM_FMT_PLUS | DOOM_FMT_SPACE), width, prec);
                break;
            }
            case 'o':
            {
                unsigned long v = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned int);
                doom_fmt_uint(&out, (size_t)v, 8, 0, 0, flags & ~(DOOM_FMT_PLUS | DOOM_FMT_SPACE), width, prec);
                break;
            }
            case 'p':
            {
                void* p = va_arg(ap, void*);
                doom_fmt_uint(&out, (size_t)p, 16, 0, 0, (flags & ~(DOOM_FMT_PLUS | DOOM_FMT_SPACE)) | DOOM_FMT_ALT, width, prec);
                break;
            }
            case 'c':
            {
                char c = (char)va_arg(ap, int);
                int pad = width > 1 ? width - 1 : 0;
                if (!(flags & DOOM_FMT_LEFT)) doom_fmt_pad(&out, ' ', pad);
                doom_fmt_putc(&out, c);
                if (flags & DOOM_FMT_LEFT) doom_fmt_pad(&out, ' ', pad);
                break;
            }
            case 's':
            {
                const char* s = va_arg(ap, const char*);
                int slen = 0;
                int pad;
                int i;
                if (!s) s = "(null)";
                if (prec >= 0)
                {
                    while (slen < prec && s[slen] != '\0') slen++;
                }
                else
                {
                    slen = doom_strlen(s);
                }
                pad = width > slen ? width - slen : 0;
                if (!(flags & DOOM_FMT_LEFT)) doom_fmt_pad(&out, ' ', pad);
                for (i = 0; i < slen; i++) doom_fmt_putc(&out, s[i]);
                if (flags & DOOM_FMT_LEFT) doom_fmt_pad(&out, ' ', pad);
                break;
            }
            case '%':
                doom_fmt_putc(&out, '%');
                break;
            default:
                doom_fmt_putc(&out, '%');
                doom_fmt_putc(&out, spec);
                break;
        }
    }

    if (buf && size > 0)
    {
        int term = out.pos < size ? out.pos : size - 1;
        buf[term] = '\0';
    }

    return out.pos;
}

int doom_snprintf(char* buf, int size, const char* fmt, ...)
{
    int ret;
    va_list ap;
    va_start(ap, fmt);
    ret = doom_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return ret;
}

void doom_printf(const char* fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    doom_vsnprintf(buf, (int)sizeof(buf), fmt, ap);
    va_end(ap);
    doom_print(buf);
}

int doom_fprint(void* handle, const char* str)
{
    return doom_write(handle, str, doom_strlen(str));
}

void doom_fprintf(void* handle, const char* fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    doom_vsnprintf(buf, (int)sizeof(buf), fmt, ap);
    va_end(ap);
    doom_fprint(handle, buf);
}


static default_t* get_default(const char* name)
{
    int i;
    for (i = 0; i < numdefaults; ++i)
    {
        if (doom_strcmp(defaults[i].name, name) == 0) return &defaults[i];
    }
    return 0;
}


void doom_set_resolution(int width, int height)
{
    if (width <= 0 || height <= 0) return;
    /* SCREENWIDTH = width; */
    /* SCREENHEIGHT = height; */
}


void doom_set_default_int(const char* name, int value)
{
    default_t* def = get_default(name);
    if (!def) return;
    def->defaultvalue = value;
}


void doom_set_default_string(const char* name, const char* value)
{
    default_t* def = get_default(name);
    if (!def) return;
    def->default_text_value = (char*)value;
}


void doom_set_vfs(const doom_vfs_t* vfs)
{
    if (vfs)
        active_vfs = *vfs;
    else
        doom_memset(&active_vfs, 0, (int)sizeof(active_vfs));
    doom_vfs_ensure_defaults();
}


void doom_set_print(doom_print_fn print_fn)
{
    legacy_print = print_fn;
    active_vfs.print = print_fn ? legacy_print_bridge : doom_vfs_print_noop;
}


void doom_set_malloc(doom_malloc_fn malloc_fn, doom_free_fn free_fn)
{
    doom_malloc = malloc_fn;
    doom_free = free_fn;
}


#define DOOM_HEAP_ALIGN 16
#define DOOM_HEAP_ALIGN_UP(x) (((x) + DOOM_HEAP_ALIGN - 1) & ~(DOOM_HEAP_ALIGN - 1))

typedef struct doom_heap_blk_s
{
    int size;
    int free;
    struct doom_heap_blk_s* next;
    struct doom_heap_blk_s* prev;
} doom_heap_blk_t;

#define DOOM_HEAP_HDR_SIZE DOOM_HEAP_ALIGN_UP((int)sizeof(doom_heap_blk_t))

static doom_heap_blk_t* doom_heap_head = 0;

static void* doom_heap_malloc(int size)
{
    doom_heap_blk_t* blk;
    int need;

    if (!doom_heap_head) return 0;
    if (size <= 0) size = 1;
    if (size > 0x7fffffff - DOOM_HEAP_HDR_SIZE - DOOM_HEAP_ALIGN) return 0;

    need = DOOM_HEAP_HDR_SIZE + DOOM_HEAP_ALIGN_UP(size);

    for (blk = doom_heap_head; blk != 0; blk = blk->next)
    {
        if (blk->free && blk->size >= need)
        {
            if (blk->size - need >= DOOM_HEAP_HDR_SIZE + DOOM_HEAP_ALIGN)
            {
                doom_heap_blk_t* rem = (doom_heap_blk_t*)((char*)blk + need);
                rem->size = blk->size - need;
                rem->free = 1;
                rem->prev = blk;
                rem->next = blk->next;
                if (blk->next) blk->next->prev = rem;
                blk->next = rem;
                blk->size = need;
            }
            blk->free = 0;
            return (void*)((char*)blk + DOOM_HEAP_HDR_SIZE);
        }
    }

    return 0;
}

static void doom_heap_free(void* ptr)
{
    doom_heap_blk_t* blk;

    if (!ptr) return;

    blk = (doom_heap_blk_t*)((char*)ptr - DOOM_HEAP_HDR_SIZE);
    blk->free = 1;

    if (blk->next && blk->next->free)
    {
        doom_heap_blk_t* nxt = blk->next;
        blk->size += nxt->size;
        blk->next = nxt->next;
        if (nxt->next) nxt->next->prev = blk;
    }

    if (blk->prev && blk->prev->free)
    {
        doom_heap_blk_t* prv = blk->prev;
        prv->size += blk->size;
        prv->next = blk->next;
        if (blk->next) blk->next->prev = prv;
    }
}

void doom_set_heap(void* buf, int size)
{
    size_t raw;
    size_t aligned;
    int adj;
    int usable;

    if (!buf || size <= DOOM_HEAP_HDR_SIZE)
    {
        doom_heap_head = 0;
        return;
    }

    raw = (size_t)buf;
    aligned = (raw + (size_t)(DOOM_HEAP_ALIGN - 1)) & ~(size_t)(DOOM_HEAP_ALIGN - 1);
    adj = (int)(aligned - raw);
    if (size - adj <= DOOM_HEAP_HDR_SIZE)
    {
        doom_heap_head = 0;
        return;
    }

    usable = (size - adj) & ~(DOOM_HEAP_ALIGN - 1);
    if (usable <= DOOM_HEAP_HDR_SIZE)
    {
        doom_heap_head = 0;
        return;
    }

    doom_heap_head = (doom_heap_blk_t*)aligned;
    doom_heap_head->size = usable;
    doom_heap_head->free = 1;
    doom_heap_head->next = 0;
    doom_heap_head->prev = 0;
    doom_set_malloc(doom_heap_malloc, doom_heap_free);
}


void doom_set_file_io(doom_open_fn open_fn,
                      doom_close_fn close_fn,
                      doom_read_fn read_fn,
                      doom_write_fn write_fn,
                      doom_seek_fn seek_fn,
                      doom_tell_fn tell_fn,
                      doom_eof_fn eof_fn)
{
    legacy_open = open_fn;
    legacy_close = close_fn;
    legacy_read = read_fn;
    legacy_write = write_fn;
    legacy_seek = seek_fn;
    legacy_tell = tell_fn;
    legacy_eof = eof_fn;
    if (active_vfs.file_struct_size < (int)sizeof(doom_legacy_file_t))
        active_vfs.file_struct_size = (int)sizeof(doom_legacy_file_t);
    active_vfs.open = open_fn ? legacy_open_bridge : doom_vfs_open_noop;
}


void doom_set_gettime(doom_gettime_fn gettime_fn)
{
    legacy_gettime_cb = gettime_fn;
    active_vfs.gettime = gettime_fn ? legacy_gettime_bridge : doom_vfs_gettime_noop;
}


void doom_set_exit(doom_exit_fn exit_fn)
{
    legacy_exit_cb = exit_fn;
    active_vfs.exit = exit_fn ? legacy_exit_bridge : doom_vfs_exit_noop;
}


void doom_set_getenv(doom_getenv_fn getenv_fn)
{
    legacy_getenv_cb = getenv_fn;
    active_vfs.getenv = getenv_fn ? legacy_getenv_bridge : doom_vfs_getenv_noop;
}


void doom_init(int argc, char** argv, int flags)
{
    doom_exited = 0;
    doom_exit_code = 0;
    if (!doom_malloc) doom_malloc = doom_malloc_noop;
    if (!doom_free) doom_free = doom_free_noop;
    doom_vfs_ensure_defaults();

    screen_buffer = 0;
    final_screen_buffer = 0;
    last_update_time = I_GetTime();

    myargc = argc;
    myargv = argv;
    doom_flags = flags;

    D_DoomMain();
}


int doom_update(void)
{
    int now;
    int delta_time;

    if (doom_exited)
        return 0;

    now = I_GetTime();
    delta_time = now - last_update_time;

    while (delta_time-- > 0 && !doom_exited)
    {
        if (is_wiping_screen)
            D_UpdateWipe();
        else
            D_DoomLoop();
    }

    last_update_time = now;
    return doom_exited ? 0 : 1;
}


int doom_force_update(void)
{
    if (doom_exited)
        return 0;

    if (is_wiping_screen)
        D_UpdateWipe();
    else
        D_DoomLoop();

    return doom_exited ? 0 : 1;
}


int doom_get_exit_code(void)
{
    return doom_exit_code;
}


const unsigned char* doom_get_framebuffer(int channels)
{
    int i, len;
    extern doom_boolean menuactive;
    extern gamestate_t gamestate; 
    extern doom_boolean automapactive;
    extern int crosshair;

    if (channels != 1 && channels != 3 && channels != 4)
        return 0;

    if (!screens[0])
        return 0;

    if (!screen_buffer)
    {
        screen_buffer = (unsigned char*)doom_malloc(SCREENWIDTH * SCREENHEIGHT);
        if (!screen_buffer)
            return 0;
    }

    doom_memcpy(screen_buffer, screens[0], SCREENWIDTH * SCREENHEIGHT);

    /* Draw crosshair */
    if (crosshair && 
        !menuactive &&
        gamestate == GS_LEVEL &&
        !automapactive)
    {
        int y;
        extern int setblocks;
        if (setblocks == 11) y = SCREENHEIGHT / 2 + 8;
        else y = SCREENHEIGHT / 2 - 8;
        for (i = 0; i < 2; ++i)
        {
            screen_buffer[SCREENWIDTH / 2 - 2 - i + y * SCREENWIDTH] = 4;
            screen_buffer[SCREENWIDTH / 2 + 2 + i + y * SCREENWIDTH] = 4;
        }
        for (i = 0; i < 2; ++i)
        {
            screen_buffer[SCREENWIDTH / 2 + (y - 2 - i) * SCREENWIDTH] = 4;
            screen_buffer[SCREENWIDTH / 2 + (y + 2 + i) * SCREENWIDTH] = 4;
        }
    }

    if (channels == 1)
    {
        return screen_buffer;
    }

    if (!final_screen_buffer)
    {
        final_screen_buffer = (unsigned char*)doom_malloc(SCREENWIDTH * SCREENHEIGHT * 4);
        if (!final_screen_buffer)
            return 0;
    }

    if (channels == 3)
    {
        for (i = 0, len = SCREENWIDTH * SCREENHEIGHT; i < len; ++i)
        {
            int k = i * 3;
            int kpal = screen_buffer[i] * 3;
            final_screen_buffer[k + 0] = screen_palette[kpal + 0];
            final_screen_buffer[k + 1] = screen_palette[kpal + 1];
            final_screen_buffer[k + 2] = screen_palette[kpal + 2];
        }
        return final_screen_buffer;
    }
    else
    {
        for (i = 0, len = SCREENWIDTH * SCREENHEIGHT; i < len; ++i)
        {
            int k = i * 4;
            int kpal = screen_buffer[i] * 3;
            final_screen_buffer[k + 0] = screen_palette[kpal + 0];
            final_screen_buffer[k + 1] = screen_palette[kpal + 1];
            final_screen_buffer[k + 2] = screen_palette[kpal + 2];
            final_screen_buffer[k + 3] = 255;
        }
        return final_screen_buffer;
    }
}


unsigned long doom_tick_midi(void)
{
    return I_TickSong();
}


short* doom_get_sound_buffer(void)
{
    I_UpdateSound();
    return mixbuffer;
}


void doom_key_down(doom_key_t key)
{
    event_t event;
    event.type = ev_keydown;
    event.data1 = (int)key;
    D_PostEvent(&event);
}


void doom_key_up(doom_key_t key)
{
    event_t event;
    event.type = ev_keyup;
    event.data1 = (int)key;
    D_PostEvent(&event);
}


void doom_button_down(doom_button_t button)
{
    event_t event;
    button_states[button] = 1;

    event.type = ev_mouse;
    event.data1 =
        (button_states[0]) |
        (button_states[1] ? 2 : 0) |
        (button_states[2] ? 4 : 0);
    event.data2 = event.data3 = 0;
    D_PostEvent(&event);
}


void doom_button_up(doom_button_t button)
{
    event_t event;
    button_states[button] = 0;

    event.type = ev_mouse;
    event.data1 =
        (button_states[0]) |
        (button_states[1] ? 2 : 0) |
        (button_states[2] ? 4 : 0);

    event.data1 =
        event.data1
        ^ (button_states[0] ? 1 : 0)
        ^ (button_states[1] ? 2 : 0)
        ^ (button_states[2] ? 4 : 0);

    event.data2 = event.data3 = 0;
    D_PostEvent(&event);
}


void doom_mouse_move(int delta_x, int delta_y)
{
    event_t event;

    event.type = ev_mouse;
    event.data1 =
        (button_states[0]) |
        (button_states[1] ? 2 : 0) |
        (button_states[2] ? 4 : 0);
    event.data2 = delta_x;
    event.data3 = -delta_y;

    if (event.data2 || event.data3)
    {
        D_PostEvent(&event);
    }
}
