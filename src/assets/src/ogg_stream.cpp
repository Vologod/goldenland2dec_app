#include "gl/assets/ogg_stream.hpp"
#include "stb_vorbis_decl.h"

namespace gl::assets {
struct OggDecoder::Impl {
    stb_vorbis* vorbis = nullptr;
    std::shared_ptr<const Bytes> bytes;
    int channels = 0;
    int sample_rate = 0;
};

std::unique_ptr<OggDecoder> OggDecoder::open(std::shared_ptr<const Bytes> bytes) {
    if (!bytes || bytes->empty()) return nullptr;
    int error = 0;
    stb_vorbis* vorbis = stb_vorbis_open_memory(bytes->data(), static_cast<int>(bytes->size()),
                                                &error, nullptr);
    if (vorbis == nullptr) return nullptr;
    const stb_vorbis_info info = stb_vorbis_get_info(vorbis);
    if (info.channels <= 0 || info.sample_rate == 0) {
        stb_vorbis_close(vorbis);
        return nullptr;
    }
    auto decoder = std::unique_ptr<OggDecoder>(new OggDecoder());
    decoder->impl_ = std::make_unique<Impl>();
    decoder->impl_->vorbis = vorbis;
    decoder->impl_->bytes = std::move(bytes);
    decoder->impl_->channels = info.channels;
    decoder->impl_->sample_rate = static_cast<int>(info.sample_rate);
    return decoder;
}

OggDecoder::~OggDecoder() {
    if (impl_ && impl_->vorbis != nullptr) stb_vorbis_close(impl_->vorbis);
}

int OggDecoder::sample_rate() const { return impl_ ? impl_->sample_rate : 0; }

int OggDecoder::channels() const { return impl_ ? impl_->channels : 0; }

int OggDecoder::read(std::int16_t* out, int samples_per_channel) {
    if (!impl_ || impl_->vorbis == nullptr || out == nullptr || samples_per_channel <= 0) return 0;
    return stb_vorbis_get_frame_short_interleaved(
        impl_->vorbis, impl_->channels, reinterpret_cast<short*>(out),
        samples_per_channel * impl_->channels);
}

void OggDecoder::seek_start() {
    if (impl_ && impl_->vorbis != nullptr) stb_vorbis_seek_start(impl_->vorbis);
}
} // namespace gl::assets
