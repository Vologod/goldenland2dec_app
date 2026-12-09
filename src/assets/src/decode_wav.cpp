#include "gl/assets/audio_clip.hpp"
#include <cstring>
#include <string>

namespace gl::assets {
namespace {
std::uint16_t rd_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}
std::uint32_t rd_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
bool tag_eq(const std::uint8_t* p, const char* t) { return std::memcmp(p, t, 4) == 0; }
Error fmt_error(std::string message) { return Error{ErrorCode::format, std::move(message)}; }
} // namespace

Result<AudioClip> decode_wav(std::span<const std::uint8_t> data) {
    if (data.size() < 12 || !tag_eq(data.data(), "RIFF") || !tag_eq(data.data() + 8, "WAVE"))
        return fmt_error("not a RIFF/WAVE file");

    std::uint16_t format = 0, channels = 0, bits = 0;
    std::uint32_t rate = 0;
    bool have_fmt = false;
    const std::uint8_t* pcm = nullptr;
    std::size_t pcm_size = 0;

    std::size_t off = 12;
    while (off + 8 <= data.size()) {
        const std::uint8_t* chunk = data.data() + off;
        std::uint32_t chunk_size = rd_u32(chunk + 4);
        const std::size_t body = off + 8;
        if (body > data.size()) break;
        if (chunk_size > data.size() - body) chunk_size = static_cast<std::uint32_t>(data.size() - body);
        if (tag_eq(chunk, "fmt ")) {
            if (chunk_size < 16) return fmt_error("short fmt chunk");
            format = rd_u16(data.data() + body);
            channels = rd_u16(data.data() + body + 2);
            rate = rd_u32(data.data() + body + 4);
            bits = rd_u16(data.data() + body + 14);
            if (format == 0xFFFE && chunk_size >= 26) format = rd_u16(data.data() + body + 24);
            have_fmt = true;
        } else if (tag_eq(chunk, "data")) {
            pcm = data.data() + body;
            pcm_size = chunk_size;
        }
        off = body + chunk_size + (chunk_size & 1u);
    }

    if (!have_fmt || pcm == nullptr) return fmt_error("missing fmt or data chunk");
    if (format != 1) return fmt_error("unsupported WAV format (not PCM)");
    if (channels != 1 && channels != 2) return fmt_error("unsupported WAV channel count");
    if (rate == 0) return fmt_error("invalid WAV sample rate");

    AudioClip clip;
    clip.channels = channels;
    clip.sample_rate = rate;
    if (bits == 16) {
        if (pcm_size % 2 != 0) return fmt_error("odd PCM16 byte count");
        const std::size_t count = pcm_size / 2;
        clip.samples.resize(count);
        for (std::size_t i = 0; i < count; ++i)
            clip.samples[i] = static_cast<std::int16_t>(
                static_cast<std::uint16_t>(pcm[2 * i] | (pcm[2 * i + 1] << 8)));
    } else if (bits == 8) {
        clip.samples.resize(pcm_size);
        for (std::size_t i = 0; i < pcm_size; ++i)
            clip.samples[i] = static_cast<std::int16_t>((static_cast<int>(pcm[i]) - 128) * 256);
    } else {
        return fmt_error("unsupported WAV bit depth");
    }
    if (clip.frame_count() == 0) return fmt_error("empty WAV data");
    return clip;
}
}
