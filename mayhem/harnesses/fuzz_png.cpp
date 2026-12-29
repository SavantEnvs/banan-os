// PNG decoder (LibImage + LibDEFLATE). probe_png is the library's own format check: load_png is
// only meant to be called on data that probes as PNG (LibImage/Image.cpp load_from_file does the same).
#include <LibImage/PNG.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	BAN::ConstByteSpan span(data, size);
	if (!LibImage::probe_png(span))
		return -1;
	auto result = LibImage::load_png(span);
	if (!result.is_error())
		(void)result.value()->width();
	return 0;
}
