#pragma once
#include "gl/assets/result.hpp"
#include <cstdint>

namespace gl::audio { class Mixer; }

namespace gl::platform {
class AudioDevice {
  public:
    AudioDevice() = default;
    ~AudioDevice();
    AudioDevice(AudioDevice&& other) noexcept;
    AudioDevice& operator=(AudioDevice&& other) noexcept;
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;

    static gl::Result<AudioDevice> open(gl::audio::Mixer& mixer);
    void close();
    bool valid() const { return device_ != 0; }

  private:
    std::uint32_t device_ = 0;
    bool owns_subsystem_ = false;
};
} // namespace gl::platform
