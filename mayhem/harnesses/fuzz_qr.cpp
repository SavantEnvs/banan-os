// QR code encoder (LibQR): Reed-Solomon, version/mask selection and module placement for arbitrary payload bytes.
#include <LibQR/QRCode.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	auto qr = LibQR::QRCode::generate(BAN::ConstByteSpan(data, size));
	if (qr.is_error())
		return 0;
	const size_t n = qr.value().size();
	for (size_t y = 0; y < n; y++)
		for (size_t x = 0; x < n; x++)
			(void)qr.value().get(x, y);
	return 0;
}
