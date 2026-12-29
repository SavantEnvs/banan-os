// Functional known-answer tests for the host-built userspace libraries (PNG, DEFLATE, netpbm, PSF, WAV).
// Usage: selftest <seed-root>. Prints "PASS <name>" / "FAIL <name>" per check; mayhem/test.sh counts them.
#include <LibAudio/AudioStreams/WAVAudioStream.h>
#include <LibDEFLATE/Decompressor.h>
#include <LibFont/Font.h>
#include <LibImage/Netbpm.h>
#include <LibImage/PNG.h>
#include <LibQR/QRCode.h>

#include <stdio.h>
#include <string>
#include <vector>

void run_libc_selftests();
void run_http_selftests();
void run_dhcp_selftests();
void run_dns_selftests();

static std::string g_root;

static std::vector<uint8_t> slurp(const char* rel)
{
	std::vector<uint8_t> out;
	FILE* f = fopen((g_root + "/" + rel).c_str(), "rb");
	if (!f)
		return out;
	uint8_t buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return out;
}

static void check(const char* name, bool ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", name);
}

static BAN::ConstByteSpan span(const std::vector<uint8_t>& v) { return BAN::ConstByteSpan(v.data(), v.size()); }

static bool decompress_eq(const char* file, LibDEFLATE::StreamType type, const char* expected, size_t repeat)
{
	auto in = slurp(file);
	LibDEFLATE::Decompressor d(type);
	auto r = d.decompress(span(in));
	if (r.is_error())
		return false;
	std::string want;
	for (size_t i = 0; i < repeat; i++)
		want += expected;
	auto& v = r.value();
	return std::string(reinterpret_cast<const char*>(v.data()), v.size()) == want;
}

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	g_root = argv[1];
	const char* text = "hello hello hello\n";

	check("deflate_zlib", decompress_eq("fuzz_deflate/testsuite/zlib.bin", LibDEFLATE::StreamType::Zlib, text, 1));
	check("deflate_gzip", decompress_eq("fuzz_deflate/testsuite/gzip.bin", LibDEFLATE::StreamType::GZip, text, 1));
	check("deflate_raw_fixed_huffman", decompress_eq("fuzz_deflate/testsuite/raw.bin", LibDEFLATE::StreamType::Raw, text, 20));
	check("deflate_stored", decompress_eq("fuzz_deflate/testsuite/stored.bin", LibDEFLATE::StreamType::Raw, text, 1));

	{
		auto in = slurp("fuzz_png/testsuite/rgb2x2.png");
		bool ok = LibImage::probe_png(span(in));
		auto r = LibImage::load_png(span(in));
		ok = ok && !r.is_error();
		if (ok)
		{
			auto& img = *r.value();
			ok = img.width() == 2 && img.height() == 2
				&& img.get_color(0, 0).as_argb() == 0xFFFF0000u && img.get_color(1, 0).as_argb() == 0xFF00FF00u
				&& img.get_color(0, 1).as_argb() == 0xFF0000FFu && img.get_color(1, 1).as_argb() == 0xFF0A141Eu;
		}
		check("png_rgb", ok);
	}
	{
		auto in = slurp("fuzz_png/testsuite/pal2x2.png");
		auto r = LibImage::load_png(span(in));
		bool ok = !r.is_error();
		if (ok)
		{
			auto& img = *r.value();
			ok = img.width() == 2 && img.get_color(0, 0).as_argb() == 0xFF010203u && img.get_color(1, 0).as_argb() == 0xFFC86432u;
		}
		check("png_palette", ok);
	}
	{
		auto in = slurp("fuzz_png/testsuite/rgb2x2.png");
		in[20] ^= 0xFF; // corrupt IHDR: must not load as the same image
		auto r = LibImage::load_png(span(in));
		check("png_corrupt_rejected_or_differs", r.is_error() || r.value()->width() != 2 || r.value()->height() != 2);
	}
	{
		// only binary P6 is implemented; ASCII P3 must probe as netpbm but be rejected on load
		auto in = slurp("fuzz_netbpm/testsuite/p3.ppm");
		check("netbpm_p3_unsupported", LibImage::probe_netbpm(span(in)) && LibImage::load_netbpm(span(in)).is_error());
	}
	{
		auto in = slurp("fuzz_netbpm/testsuite/p6.ppm");
		auto r = LibImage::load_netbpm(span(in));
		bool ok = !r.is_error();
		if (ok)
			ok = r.value()->width() == 2 && r.value()->height() == 1 && r.value()->get_color(1, 0).as_argb() == 0xFF00FF00u;
		check("netbpm_p6", ok);
	}
	{
		auto in = slurp("fuzz_psf/testsuite/font1.psf");
		auto f = LibFont::Font::load(span(in));
		bool ok = !f.is_error();
		if (ok)
		{
			auto& font = f.value();
			ok = font.width() == 8 && font.height() == 8 && font.has_glyph(255) && !font.has_glyph(256)
				&& font.glyph(3)[1] == 0x3c && font.glyph(3)[4] == 0x7e;
		}
		check("psf1", ok);
	}
	{
		auto in = slurp("fuzz_psf/testsuite/font2_uni.psf");
		auto f = LibFont::Font::load(span(in));
		bool ok = !f.is_error();
		if (ok)
		{
			auto& font = f.value();
			ok = font.width() == 8 && font.height() == 8 && font.has_glyph('A') && font.has_glyph('B')
				&& !font.has_glyph('C') && font.glyph('B')[0] == 0x18;
		}
		check("psf2_unicode_table", ok);
	}
	{
		auto in = slurp("fuzz_wav/testsuite/pcm16.wav");
		bool ok = LibAudio::WAVAudioStream::can_load_from(span(in));
		auto s = LibAudio::WAVAudioStream::create(span(in));
		ok = ok && !s.is_error();
		if (ok)
		{
			auto& st = *s.value();
			ok = st.channels() == 1 && st.sample_rate() == 8000 && st.samples_remaining() == 4;
			float a = st.get_sample(), b = st.get_sample(), c = st.get_sample(), d = st.get_sample();
			ok = ok && a == 0.0f && b > 0.49f && b < 0.51f && c < -0.49f && c > -0.51f && d == 1.0f;
		}
		check("wav_pcm16", ok);
	}
	{
		const char* msg = "HELLO WORLD";
		auto qr = LibQR::QRCode::generate(BAN::ConstByteSpan(reinterpret_cast<const uint8_t*>(msg), 11));
		bool ok = !qr.is_error();
		if (ok)
		{
			auto& q = qr.value();
			const size_t n = q.size();
			// version 1 is 21 modules; the top-left finder pattern is a 7x7 dark ring around a 3x3 dark core
			ok = n == 21 && q.get(0, 0) && q.get(6, 0) && q.get(0, 6) && q.get(6, 6) && !q.get(1, 1) && !q.get(5, 5) && q.get(3, 3)
				&& q.get(n - 1, 0) && q.get(n - 7, 0) && !q.get(n - 6, 1);
		}
		check("qr_finder_patterns", ok);
	}
	run_libc_selftests();
	run_http_selftests();
	run_dhcp_selftests();
	run_dns_selftests();
	return 0;
}
