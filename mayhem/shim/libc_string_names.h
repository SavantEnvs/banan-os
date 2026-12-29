// Force-included before LibC string.cpp when it is built on the host. The host headers are read first
// (with their real declarations); only then is every function string.cpp defines renamed banan_<name>,
// so the definitions live next to the host libc instead of replacing it.
#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define memccpy banan_memccpy
#define memchr banan_memchr
#define memcmp banan_memcmp
#define memcpy banan_memcpy
#define memmove banan_memmove
#define memset banan_memset
#define stpcpy banan_stpcpy
#define stpncpy banan_stpncpy
#define strcasestr banan_strcasestr
#define strcat banan_strcat
#define strchr banan_strchr
#define strchrnul banan_strchrnul
#define strcmp banan_strcmp
#define strcpy banan_strcpy
#define strcspn banan_strcspn
#define strdup banan_strdup
#define strlen banan_strlen
#define strncat banan_strncat
#define strncmp banan_strncmp
#define strncpy banan_strncpy
#define strndup banan_strndup
#define strnlen banan_strnlen
#define strpbrk banan_strpbrk
#define strrchr banan_strrchr
#define strsep banan_strsep
#define strspn banan_strspn
#define strstr banan_strstr
#define strtok banan_strtok
#define strtok_r banan_strtok_r

// banan-os's own headers declare these with C linkage (that is what its string.h does); declare the
// renamed symbols the same way so definitions that use each other before their definition resolve.
extern "C" {
void* memccpy(void* __restrict, const void* __restrict, int, size_t);
void* memchr(const void*, int, size_t);
int memcmp(const void*, const void*, size_t);
void* memcpy(void* __restrict, const void* __restrict, size_t);
void* memmove(void*, const void*, size_t);
void* memset(void*, int, size_t);
char* stpcpy(char* __restrict, const char* __restrict);
char* stpncpy(char* __restrict, const char* __restrict, size_t);
char* strcasestr(const char*, const char*);
char* strcat(char* __restrict, const char* __restrict);
char* strchr(const char*, int);
char* strchrnul(const char*, int);
int strcmp(const char*, const char*);
char* strcpy(char* __restrict, const char* __restrict);
size_t strcspn(const char*, const char*);
char* strdup(const char*);
size_t strlen(const char*);
char* strncat(char* __restrict, const char* __restrict, size_t);
int strncmp(const char*, const char*, size_t);
char* strncpy(char* __restrict, const char* __restrict, size_t);
char* strndup(const char*, size_t);
size_t strnlen(const char*, size_t);
char* strpbrk(const char*, const char*);
char* strrchr(const char*, int);
char* strsep(char** __restrict, const char* __restrict);
size_t strspn(const char*, const char*);
char* strstr(const char*, const char*);
char* strtok(char* __restrict, const char* __restrict);
char* strtok_r(char* __restrict, const char* __restrict, char** __restrict);
}
