#pragma once
#include "gl/assets/bytes.hpp"
#include <cstdint>
#include <memory>

namespace gl::assets {
class OggDecoder {
  public:
    static std::unique_ptr<OggDecoder> open(std::shared_ptr<const Bytes> bytes);
    ~OggDecoder();

    OggDecoder(const OggDecoder&) = delete;
    OggDecoder& operator=(const OggDecoder&) = delete;

    int sample_rate() const;
    int channels() const;
    int read(std::int16_t* out, int samples_per_channel);
    void seek_start();

  private:
    struct Impl;
    OggDecoder() = default;
    std::unique_ptr<Impl> impl_;
};
} // namespace gl::assets
