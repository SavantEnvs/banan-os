// RIFF/WAV parser (LibAudio). create() ASSERTs can_load_from(), which is its documented precondition.
#include <LibAudio/AudioStreams/WAVAudioStream.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	BAN::ConstByteSpan span(data, size);
	if (!LibAudio::WAVAudioStream::can_load_from(span))
		return -1;
	auto stream = LibAudio::WAVAudioStream::create(span);
	if (stream.is_error())
		return 0;
	auto& s = *stream.value();
	for (uint32_t i = 0; i < s.samples_remaining() && i < 4096; i++)
		(void)s.get_sample();
	return 0;
}
