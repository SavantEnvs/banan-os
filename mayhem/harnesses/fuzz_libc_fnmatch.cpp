// banan-os LibC fnmatch.cpp, built on the host with fnmatch renamed banan_fnmatch.
// Input: byte 0 = flags (the four defined FNM_ bits), then pattern, NUL, string.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "libc_fnmatch_names.h"


static char* exact_cstr(const uint8_t* p, size_t n)
{
	char* b = static_cast<char*>(malloc(n + 1));
	memcpy(b, p, n);
	b[n] = '\0';
	return b;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 1)
		return -1;
	const int flags = data[0] & (FNM_PATHNAME | FNM_PERIOD | FNM_NOESCAPE | FNM_CASEFOLD);
	data++; size--;
	const uint8_t* nul = static_cast<const uint8_t*>(memchr(data, 0, size));
	const size_t plen = nul ? static_cast<size_t>(nul - data) : size;
	char* pattern = exact_cstr(data, plen);
	char* string = nul ? exact_cstr(nul + 1, size - plen - 1) : exact_cstr(data, 0);
	banan_fnmatch(pattern, string, flags);
	free(pattern);
	free(string);
	return 0;
}
