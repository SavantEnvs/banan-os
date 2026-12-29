// Host build of banan-os LibC fnmatch.cpp: rename fnmatch to banan_fnmatch and use banan's <fnmatch.h>.
#define fnmatch banan_fnmatch
#include "../../userspace/libraries/LibC/include/fnmatch.h"
