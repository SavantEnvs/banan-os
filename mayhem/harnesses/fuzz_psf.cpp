// PSF1/PSF2 console font loader (LibFont).
#include <LibFont/Font.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	auto font = LibFont::Font::load(BAN::ConstByteSpan(data, size));
	if (!font.is_error())
		(void)font.value().has_glyph('A');
	return 0;
}
