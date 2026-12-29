// banan-os LibC string.cpp (strncmp, strnlen, strchr, strstr, memchr, memcmp, ...) built on the host with
// every function renamed banan_<name> (mayhem/build.sh), differential against the host libc.
// Buffers are heap allocated with a small, fixed slack after the data (SLACK bytes) and a varying start offset,
// so ASan still catches any read/write beyond that (upstream fixed such a bug in strncmp, commit e99e3e423c).
// The slack exists because this LibC deliberately over-reads: memchr/strlen use aligned 16-byte loads and strncmp
// unaligned 16-byte loads that it keeps inside the current 4 KiB page ("align to not cross into an invalid page
// boundary"), so reading up to 15 bytes past the terminator inside the same page is its documented design and
// would otherwise make ASan flag nearly every input. NUL-terminated string arguments hold strlen+1 bytes while
// `n` is unconstrained: a conforming strncmp/strnlen must stop at the terminator.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>


extern "C" {
int banan_strncmp(const char*, const char*, size_t);
int banan_strcmp(const char*, const char*);
int banan_memcmp(const void*, const void*, size_t);
void* banan_memchr(const void*, int, size_t);
size_t banan_strlen(const char*);
size_t banan_strnlen(const char*, size_t);
char* banan_strchr(const char*, int);
char* banan_strrchr(const char*, int);
char* banan_strstr(const char*, const char*);
char* banan_strpbrk(const char*, const char*);
size_t banan_strspn(const char*, const char*);
size_t banan_strcspn(const char*, const char*);
char* banan_strncpy(char*, const char*, size_t);
char* banan_strncat(char*, const char*, size_t);
void* banan_memcpy(void*, const void*, size_t);
void* banan_memmove(void*, const void*, size_t);
void* banan_memset(void*, int, size_t);
}

static int sign(int v) { return (v > 0) - (v < 0); }

static constexpr size_t SLACK = 16;
static unsigned g_offset;           // start offset inside the allocation (0..15), set per input
static char* g_bases[16];
static size_t g_base_count;

// returns a pointer `g_offset` bytes into a malloc block that has SLACK bytes after the n requested bytes
static char* alloc_slack(size_t n)
{
	char* base = static_cast<char*>(malloc(g_offset + n + SLACK));
	g_bases[g_base_count++] = base;
	return base + g_offset;
}

static void free_all()
{
	while (g_base_count)
		free(g_bases[--g_base_count]);
}

static char* exact(const uint8_t* p, size_t n)
{
	char* b = alloc_slack(n);
	memcpy(b, p, n);
	return b;
}

// exact-size NUL-terminated copy of the bytes up to the first NUL
static char* cstr(const uint8_t* p, size_t n)
{
	size_t len = 0;
	while (len < n && p[len]) len++;
	char* b = alloc_slack(len + 1);
	memcpy(b, p, len);
	b[len] = '\0';
	return b;
}

#define CHECK(c) do { if (!(c)) __builtin_trap(); } while (0)

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 4)
		return -1;
	const unsigned op = data[0] % 14;
	const size_t n = static_cast<size_t>(data[1]) * (data[2] % 8 + 1) % 300;
	const size_t split = data[3];
	g_offset = data[1] % 16;
	const int c0 = data[2];   // a search byte taken from the header, so it does not depend on the payload length
	data += 4; size -= 4;
	const size_t alen = split < size ? split : size;
	const uint8_t* a = data;
	const uint8_t* b = data + alen;
	const size_t blen = size - alen;

	char* s1 = cstr(a, alen);
	char* s2 = cstr(b, blen);

	switch (op)
	{
		case 0: CHECK(sign(banan_strncmp(s1, s2, n)) == sign(strncmp(s1, s2, n))); break;
		case 1: CHECK(sign(banan_strcmp(s1, s2)) == sign(strcmp(s1, s2))); break;
		case 2: CHECK(banan_strnlen(s1, n) == strnlen(s1, n)); break;
		case 3: CHECK(banan_strlen(s1) == strlen(s1)); break;
		case 4: CHECK(banan_strchr(s1, c0) == strchr(s1, c0)); break;
		case 5: { int c = blen ? b[0] : 'a'; CHECK(banan_strrchr(s1, c) - s1 == strrchr(s1, c) - s1 || (!banan_strrchr(s1, c) && !strrchr(s1, c))); break; }
		case 6: { char* x = banan_strstr(s1, s2); char* y = strstr(s1, s2); CHECK((x == nullptr) == (y == nullptr) && (!x || x - s1 == y - s1)); break; }
		case 7: CHECK(banan_strspn(s1, s2) == strspn(s1, s2)); break;
		case 8: CHECK(banan_strcspn(s1, s2) == strcspn(s1, s2)); break;
		case 9: { char* x = banan_strpbrk(s1, s2); char* y = strpbrk(s1, s2); CHECK((x == nullptr) == (y == nullptr) && (!x || x - s1 == y - s1)); break; }
		case 10: // memcmp / memchr over exact-size, unterminated buffers
		{
			const size_t m = alen < blen ? alen : blen;
			char* m1 = exact(a, m); char* m2 = exact(b, m);
			CHECK(sign(banan_memcmp(m1, m2, m)) == sign(memcmp(m1, m2, m)));
			const int c = c0;
			CHECK(banan_memchr(m1, c, m) == memchr(m1, c, m));
			break;
		}
		case 11: // strncpy into an exact n-byte buffer
		{
			if (n == 0) break;
			char* d1 = alloc_slack(n); char* d2 = alloc_slack(n);
			banan_strncpy(d1, s1, n); strncpy(d2, s1, n);
			CHECK(memcmp(d1, d2, n) == 0);
			break;
		}
		case 12: // strncat onto a buffer with exactly enough room
		{
			const size_t l1 = strlen(s1), l2 = strnlen(s2, n);
			char* d1 = alloc_slack(l1 + l2 + 1); char* d2 = alloc_slack(l1 + l2 + 1);
			memcpy(d1, s1, l1 + 1); memcpy(d2, s1, l1 + 1);
			banan_strncat(d1, s2, n); strncat(d2, s2, n);
			CHECK(strcmp(d1, d2) == 0);
			break;
		}
		case 13: // memcpy / memmove / memset on exact-size buffers
		{
			char* src = exact(a, alen); char* d1 = alloc_slack(alen); char* d2 = alloc_slack(alen);
			banan_memcpy(d1, src, alen); memcpy(d2, src, alen);
			CHECK(memcmp(d1, d2, alen) == 0);
			banan_memmove(d1, src, alen);
			CHECK(memcmp(d1, d2, alen) == 0);
			banan_memset(d1, blen ? b[0] : 0, alen); memset(d2, blen ? b[0] : 0, alen);
			CHECK(memcmp(d1, d2, alen) == 0);
			break;
		}
	}
	free_all();
	return 0;
}
