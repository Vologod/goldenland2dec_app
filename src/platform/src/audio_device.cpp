#include "gl/platform/audio_device.hpp"
#include "gl/audio/mixer.hpp"
#include <SDL.h>
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>

namespace gl::platform {
namespace {
void audio_callback(void* userdata, Uint8* stream, int len) {
    auto* mixer = static_cast<gl::audio::Mixer*>(userdata);
    std::memset(stream, 0, static_cast<std::size_t>(len));
    const int frames = len / static_cast<int>(sizeof(std::int16_t) * 2);
    mixer->mix(reinterpret_cast<std::int16_t*>(stream), frames);
}
} // namespace

AudioDevice::~AudioDevice() { close(); }

AudioDevice::AudioDevice(AudioDevice&& other) noexcept
    : device_(other.device_), owns_subsystem_(other.owns_subsystem_) {
    other.device_ = 0;
    other.owns_subsystem_ = false;
}

AudioDevice& AudioDevice::operator=(AudioDevice&& other) noexcept {
    if (this != &other) {
        close();
        device_ = other.device_;
        owns_subsystem_ = other.owns_subsystem_;
        other.device_ = 0;
        other.owns_subsystem_ = false;
    }
    return *this;
}

void AudioDevice::close() {
    if (device_ != 0) {
        SDL_CloseAudioDevice(device_);
        device_ = 0;
    }
    if (owns_subsystem_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        owns_subsystem_ = false;
    }
}

gl::Result<AudioDevice> AudioDevice::open(gl::audio::Mixer& mixer) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        return gl::Error{gl::ErrorCode::io, std::string("SDL audio init: ") + SDL_GetError()};

    SDL_AudioSpec want{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = &audio_callback;
    want.userdata = &mixer;

    SDL_AudioSpec have{};
    const SDL_AudioDeviceID id =
        SDL_OpenAudioDevice(nullptr, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (id == 0) {
        const std::string error = SDL_GetError();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return gl::Error{gl::ErrorCode::io, std::string("SDL_OpenAudioDevice: ") + error};
    }

    mixer.set_output(have.freq, have.channels);
    AudioDevice device;
    device.device_ = id;
    device.owns_subsystem_ = true;
    SDL_PauseAudioDevice(id, 0);
    return device;
}
} // namespace gl::platform
