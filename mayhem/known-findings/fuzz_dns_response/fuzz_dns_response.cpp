// resolver DNS reply parser: read_dns_response(int socket) (header, question skipping, name decompression, A/CNAME
// answers). The input is delivered as one datagram on a real AF_UNIX datagram socketpair, so the program's own
// recvfrom path runs unchanged. main() of the program is renamed out of the way.
#define main resolver_main
#include "../../userspace/programs/resolver/main.cpp"
#undef main

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	// An empty input is "no reply arrived": there is no datagram to hand to the parser. (The same missing length
	// check is reached, and reported, by every 1..11 byte input; libFuzzer's initial empty unit would otherwise
	// abort the run's start-up check before any input is explored.)
	if (size == 0)
		return -1;
	int sv[2];
	if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) == -1)
		return 0;
	if (send(sv[0], data, size, 0) == static_cast<ssize_t>(size))
	{
		auto response = read_dns_response(sv[1]);
		if (response.has_value())
			(void)response->entries.size();
	}
	close(sv[0]);
	close(sv[1]);
	return 0;
}
