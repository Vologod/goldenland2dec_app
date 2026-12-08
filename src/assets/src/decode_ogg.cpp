#include "gl/assets/audio_clip.hpp"
#include <cstdlib>

extern "C" int stb_vorbis_decode_memory(const unsigned char* mem, int len, int* channels,
                                        int* sample_rate, short** output);

namespace gl::assets {
Result<AudioClip> decode_ogg(std::span<const std::uint8_t> data) {
    if (data.empty()) return Error{ErrorCode::format, "empty Ogg data"};
    int channels = 0;
    int sample_rate = 0;
    short* output = nullptr;
    const int frames = stb_vorbis_decode_memory(data.data(), static_cast<int>(data.size()),
                                                &channels, &sample_rate, &output);
    if (frames < 0) {
        if (output != nullptr) std::free(output);
        return Error{ErrorCode::format, "invalid Ogg Vorbis data"};
    }
    if (frames == 0 || output == nullptr || channels <= 0 || sample_rate <= 0) {
        if (output != nullptr) std::free(output);
        return Error{ErrorCode::format, "empty Ogg Vorbis stream"};
    }
    AudioClip clip;
    clip.channels = static_cast<std::uint16_t>(channels);
    clip.sample_rate = static_cast<std::uint32_t>(sample_rate);
    clip.samples.assign(output, output + static_cast<std::size_t>(frames) * channels);
    std::free(output);
    return clip;
}
}
