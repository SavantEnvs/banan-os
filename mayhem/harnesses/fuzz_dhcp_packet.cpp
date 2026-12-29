// dhcp-client reply parser: read_dhcp_packet(int socket) (recvfrom, header/cookie checks, parse_dhcp_packet).
// The input is delivered as one datagram on a real AF_UNIX datagram socketpair, so the program's own recvfrom
// path runs unchanged. main() of the program is renamed out of the way.
#define main dhcp_client_main
#include "../../userspace/programs/dhcp-client/main.cpp"
#undef main

#include <sys/socket.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	int sv[2];
	if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) == -1)
		return 0;
	if (send(sv[0], data, size, 0) == static_cast<ssize_t>(size))
	{
		auto info = read_dhcp_packet(sv[1]);
		if (info.has_value())
			(void)(info->routers.size() + info->dns.size());
	}
	close(sv[0]);
	close(sv[1]);
	return 0;
}
