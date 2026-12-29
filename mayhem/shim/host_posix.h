// Force-included for the userspace programs (http-server, dhcp-client): banan-os's headers pull these in
// transitively, glibc's do not.
#pragma once
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
