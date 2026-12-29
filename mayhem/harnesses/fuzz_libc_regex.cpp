// banan-os LibC POSIX regex (regex.cpp: regcomp/regexec/regfree), built on the host with the API renamed
// banan_*. Input: byte 0 = cflags selector, byte 1 = eflags selector, then pattern, NUL, subject.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "libc_regex_names.h"

static char* exact_cstr(const uint8_t* p, size_t n)
{
	char* b = static_cast<char*>(malloc(n + 1));
	memcpy(b, p, n);
	b[n] = '\0';
	return b;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 2)
		return -1;
	const int cflags = data[0] & (REG_EXTENDED | REG_ICASE | REG_NOSUB | REG_NEWLINE);
	const int eflags = data[1] & (REG_NOTBOL | REG_NOTEOL);
	data += 2; size -= 2;

	const uint8_t* nul = static_cast<const uint8_t*>(memchr(data, 0, size));
	const size_t plen = nul ? static_cast<size_t>(nul - data) : size;
	char* pattern = exact_cstr(data, plen);
	char* subject = nul ? exact_cstr(nul + 1, size - plen - 1) : exact_cstr(data, 0);

	regex_t re;
	memset(&re, 0, sizeof(re));
	if (banan_regcomp(&re, pattern, cflags) == 0)
	{
		regmatch_t matches[8];
		banan_regexec(&re, subject, 8, matches, eflags);
		banan_regexec(&re, subject, 0, nullptr, eflags);
		banan_regfree(&re);
	}
	free(pattern);
	free(subject);
	return 0;
}
