// PBM/PGM/PPM decoder (LibImage Netbpm.cpp), gated by the library's probe_netbpm like Image::load_from_file.
#include <LibImage/Netbpm.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	BAN::ConstByteSpan span(data, size);
	if (!LibImage::probe_netbpm(span))
		return -1;
	auto result = LibImage::load_netbpm(span);
	if (!result.is_error())
		(void)result.value()->width();
	return 0;
}
