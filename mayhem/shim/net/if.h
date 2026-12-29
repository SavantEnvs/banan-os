// glibc's <net/if.h> lacks banan-os's ifreq members (ifru_gwaddr, SIOCSIFGWADDR) that dhcp-client uses;
// use banan's own header, which only needs <sys/cdefs.h> and <sys/socket.h> from the host.
#include "../../../userspace/libraries/LibC/include/net/if.h"
