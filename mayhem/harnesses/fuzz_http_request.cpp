// http-server request parser: HTTPServer::get_http_request (request line, headers, Content-Length, body slice).
// The parser only reads a byte vector; the socket loop that fills it is not involved. The method is private, so
// the harness includes the .cpp with `private` opened. Input = the bytes a client has sent so far.
#define private public
#include "../../userspace/programs/http-server/HTTPServer.cpp"
#undef private

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	BAN::Vector<uint8_t> bytes;
	if (bytes.resize(size).is_error())
		return 0;
	if (size)
		memcpy(bytes.data(), data, size);

	HTTPServer server;
	auto request = server.get_http_request(bytes);
	if (!request.is_error())
	{
		volatile size_t sink = request.value().method.size() + request.value().path.size()
			+ request.value().version.size() + request.value().body.size();
		for (const auto& header : request.value().headers)
			sink = sink + header.name.size() + header.value.size();
		(void)sink;
	}
	return 0;
}
