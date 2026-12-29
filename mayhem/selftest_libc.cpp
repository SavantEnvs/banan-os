// Known-answer checks for the host-built banan-os LibC pieces (string.cpp, regex.cpp, fnmatch.cpp).
#include <stdio.h>
#include <string.h>

#include "libc_fnmatch_names.h"
#include "libc_regex_names.h"

extern "C" {
int banan_strncmp(const char*, const char*, size_t);
size_t banan_strnlen(const char*, size_t);
char* banan_strstr(const char*, const char*);
}

static void check(const char* name, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", name); }

void run_libc_selftests()
{
	check("libc_strncmp", banan_strncmp("abcdefghijklmnopqrstuvwxyz", "abcdefghijklmnopqrstuvwxzz", 26) < 0
		&& banan_strncmp("abc", "abd", 2) == 0 && banan_strncmp("abc", "abc", 100) == 0 && banan_strncmp("b", "a", 1) > 0);
	check("libc_strnlen_strstr", banan_strnlen("hello", 100) == 5 && banan_strnlen("hello", 3) == 3
		&& banan_strstr("hello world", "o w") != nullptr && banan_strstr("hello", "xyz") == nullptr);

	regex_t re;
	bool ok = banan_regcomp(&re, "a+b", REG_EXTENDED) == 0;
	regmatch_t m[2];
	if (ok)
	{
		ok = banan_regexec(&re, "xaab", 2, m, 0) == 0 && m[0].rm_so == 1 && m[0].rm_eo == 4
			&& banan_regexec(&re, "xxxx", 0, nullptr, 0) == REG_NOMATCH;
		banan_regfree(&re);
	}
	check("libc_regex", ok);

	check("libc_fnmatch", banan_fnmatch("*.c", "foo.c", 0) == 0 && banan_fnmatch("*.c", "foo.h", 0) == FNM_NOMATCH
		&& banan_fnmatch("f?o[abc]", "fooB", FNM_CASEFOLD) == 0 && banan_fnmatch("*", "a/b", FNM_PATHNAME) == FNM_NOMATCH);
}
