// DEFLATE decompressor (LibDEFLATE): all three stream types over the whole input, then the
// streaming overload with a small output buffer.
#include <LibDEFLATE/Decompressor.h>

#include <initializer_list>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	BAN::ConstByteSpan input(data, size);

	for (auto type : { LibDEFLATE::StreamType::Raw, LibDEFLATE::StreamType::Zlib, LibDEFLATE::StreamType::GZip })
	{
		LibDEFLATE::Decompressor decompressor(type);
		(void)decompressor.decompress(input);
	}

	{
		LibDEFLATE::Decompressor decompressor(LibDEFLATE::StreamType::Raw);
		uint8_t out[64];
		size_t consumed_total = 0;
		for (int i = 0; i < 100000 && consumed_total <= size; i++)
		{
			size_t consumed = 0, produced = 0;
			auto status = decompressor.decompress(input.slice(consumed_total), consumed, BAN::ByteSpan(out, sizeof(out)), produced);
			consumed_total += consumed;
			if (status.is_error() || status.value() != LibDEFLATE::Decompressor::Status::NeedMoreOutput)
				break;
		}
	}
	return 0;
}
