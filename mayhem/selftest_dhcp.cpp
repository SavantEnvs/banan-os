// Known-answer check for the dhcp-client reply parser (read_dhcp_packet -> parse_dhcp_packet) over a socketpair.
#define main dhcp_client_main
#include "../userspace/programs/dhcp-client/main.cpp"
#undef main

static void check(const char* name, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", name); }

static BAN::Optional<DHCPPacketInfo> feed(const uint8_t* d, size_t n)
{
	int sv[2];
	if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) == -1)
		return {};
	send(sv[0], d, n, 0);
	auto r = read_dhcp_packet(sv[1]);
	close(sv[0]);
	close(sv[1]);
	return r;
}

void run_dhcp_selftests()
{
	uint8_t pkt[240 + 64] = {};
	pkt[0] = 2; pkt[1] = 1; pkt[2] = 6;
	pkt[16] = 10; pkt[17] = 0; pkt[18] = 2; pkt[19] = 15; // yiaddr
	pkt[236] = 0x63; pkt[237] = 0x82; pkt[238] = 0x53; pkt[239] = 0x63;
	const uint8_t opts[] = { 53,1,2, 1,4,255,255,255,0, 3,4,10,0,2,2, 6,8,10,0,2,3,8,8,8,8, 54,4,10,0,2,2, 255 };
	memcpy(pkt + 240, opts, sizeof(opts));

	auto r = feed(pkt, 240 + sizeof(opts));
	bool ok = r.has_value() && r->message_type == DHCPOFFER
		&& r->address == BAN::IPv4Address(10, 0, 2, 15) && r->subnet == BAN::IPv4Address(255, 255, 255, 0)
		&& r->server == BAN::IPv4Address(10, 0, 2, 2)
		&& r->routers.size() == 1 && r->routers[0] == BAN::IPv4Address(10, 0, 2, 2)
		&& r->dns.size() == 2 && r->dns[1] == BAN::IPv4Address(8, 8, 8, 8);
	check("dhcp_offer_parse", ok);

	pkt[236] = 0; // wrong magic cookie
	check("dhcp_bad_cookie_rejected", !feed(pkt, 240 + sizeof(opts)).has_value());
}
