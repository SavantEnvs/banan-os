// Known-answer checks for the http-server request parser (HTTPServer::get_http_request).
#define private public
#include "../userspace/programs/http-server/HTTPServer.cpp"
#undef private

static void check(const char* name, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", name); }

static BAN::Vector<uint8_t> bytes_of(const char* s)
{
	BAN::Vector<uint8_t> v;
	MUST(v.resize(strlen(s)));
	memcpy(v.data(), s, strlen(s));
	return v;
}

// The StringViews in the request point into the byte vector, and get_http_request memmoves the following pipelined
// request over the consumed one, so the known-answer input holds exactly one request.
void run_http_selftests()
{
	HTTPServer server;
	{
		auto bytes = bytes_of("POST /form?x=1 HTTP/1.1\r\nHost: banan\r\ncontent-LENGTH:  5 \r\n\r\nhello");
		auto r = server.get_http_request(bytes);
		bool ok = !r.is_error();
		if (ok)
		{
			auto& q = r.value();
			ok = q.method == "POST"_sv && q.path == "/form?x=1"_sv && q.version == "HTTP/1.1"_sv
				&& q.headers.size() == 2 && q.headers[0].name == "Host"_sv && q.headers[0].value == "banan"_sv
				&& q.headers[1].value == "5"_sv
				&& q.body.size() == 5 && memcmp(q.body.data(), "hello", 5) == 0
				&& bytes.empty(); // the consumed request is removed from the buffer
		}
		check("http_request_post_body", ok);
	}
	{
		auto bytes = bytes_of("GET / HTTP/1.1\r\nHost: x\r\n");
		auto incomplete = server.get_http_request(bytes);
		auto bad = bytes_of("GET / HTTP/1.1\r\nnocolon\r\n\r\n");
		auto bad_r = server.get_http_request(bad);
		auto short_body = bytes_of("POST / HTTP/1.1\r\nContent-Length: 10\r\n\r\nabc");
		auto short_r = server.get_http_request(short_body);
		check("http_request_rejects", incomplete.is_error() && incomplete.error().get_error_code() == ENODATA
			&& bad_r.is_error() && bad_r.error().get_error_code() == EINVAL
			&& short_r.is_error() && short_r.error().get_error_code() == ENODATA);
	}
}
