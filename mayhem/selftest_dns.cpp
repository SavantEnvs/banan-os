// Known-answer check for the resolver DNS reply parser (read_dns_response) over a socketpair.
#define main resolver_main
#include "../userspace/programs/resolver/main.cpp"
#undef main

static void check(const char* name, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", name); }

void run_dns_selftests()
{
	static const uint8_t reply[] = {
		0x12, 0x34, 0x81, 0x80, 0, 1, 0, 2, 0, 0, 0, 0,
		7,'e','x','a','m','p','l','e',3,'c','o','m',0, 0, 1, 0, 1,                       // question
		0xc0, 0x0c, 0, 5, 0, 1, 0, 0, 0, 60, 0, 5, 3,'w','w','w',0,                      // CNAME www
		0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 1, 0x2c, 0, 4, 93, 184, 216, 34,                   // A 93.184.216.34
	};
	int sv[2];
	bool ok = socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) == 0;
	if (ok)
	{
		send(sv[0], reply, sizeof(reply), 0);
		auto r = read_dns_response(sv[1]);
		close(sv[0]);
		close(sv[1]);
		ok = r.has_value() && r->id == 0x1234 && r->entries.size() == 2
			&& r->entries[0].name == "example.com" && r->entries[0].entry.type == QTYPE::CNAME
			&& r->entries[0].entry.cname == "www"
			&& r->entries[1].entry.type == QTYPE::A && r->entries[1].entry.address == BAN::IPv4Address(93, 184, 216, 34);
	}
	check("dns_cname_and_a_record", ok);
}
