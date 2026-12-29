// Host build of banan-os LibC regex.cpp: rename the POSIX regex API to banan_* and pull in banan's own
// <regex.h> (same include guard as glibc's, so it wins) so regex_t has banan's layout.
// banan-os limits.h: RE_DUP_MAX is _POSIX_RE_DUP_MAX (255); glibc limits.h does not define it.
#ifndef RE_DUP_MAX
#define RE_DUP_MAX 255
#endif
#define regcomp banan_regcomp
#define regexec banan_regexec
#define regfree banan_regfree
#define regerror banan_regerror
#include "../../userspace/libraries/LibC/include/regex.h"
