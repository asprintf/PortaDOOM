#ifndef __DOOM_CONFIG_H__
#define __DOOM_CONFIG_H__


#include "DOOM.h"


#define doom_abs(x) ((x) < 0 ? -(x) : (x))


extern char error_buf[260];
extern int doom_flags;
extern doom_malloc_fn doom_malloc;
extern doom_free_fn doom_free;

void doom_print(const char* str);
void doom_gettime(int* sec, int* usec);
void doom_exit(int code);
char* doom_getenv(const char* var);
void* doom_open(const char* filename, const char* mode);
void doom_close(void* handle);
int doom_read(void* handle, void* buf, int count);
int doom_read_at(void* handle, void* buf, int count, int offset);
int doom_write(void* handle, const void* buf, int count);
int doom_file_size(void* handle);


const char* doom_itoa(int i, int radix);
const char* doom_ctoa(char c);
const char* doom_ptoa(void* p);
void doom_memset(void* ptr, int value, int num);
void* doom_memcpy(void* destination, const void* source, int num);
int doom_fprint(void* handle, const char* str);
int doom_strlen(const char* str);
char* doom_concat(char* dst, const char* src);
char* doom_strcpy(char* destination, const char* source);
char* doom_strncpy(char* destination, const char* source, int num);
int doom_strcmp(const char* str1, const char* str2);
int doom_strncmp(const char* str1, const char* str2, int n);
int doom_strcasecmp(const char* str1, const char* str2);
int doom_strncasecmp(const char* str1, const char* str2, int n);
int doom_atoi(const char* str);
int doom_atox(const char* str);
int doom_toupper(int c);
int doom_vsnprintf(char* buf, int size, const char* fmt, va_list ap);
int doom_snprintf(char* buf, int size, const char* fmt, ...);
void doom_printf(const char* fmt, ...);
void doom_fprintf(void* handle, const char* fmt, ...);


#endif
