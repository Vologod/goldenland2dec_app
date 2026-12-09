#pragma once
#include <cstdint>

namespace gl::audio {

class StreamSource {
  public:
    virtual ~StreamSource() = default;
    virtual int pull(std::int16_t* out, int frames) = 0;
    virtual bool finished() const = 0;
    virtual void request_stop() = 0;
    virtual bool valid() const { return true; }
};

}
