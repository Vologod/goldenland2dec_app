#include "gl/audio/audio_stream.hpp"
#include "gl/assets/ogg_stream.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

namespace gl::audio {
namespace {
constexpr std::size_t kRingFrames = 1u << 15;

std::uint16_t rd_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}
std::uint32_t rd_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
bool tag_eq(const std::uint8_t* p, const char* t) { return std::memcmp(p, t, 4) == 0; }

std::int16_t to_s16(float v) {
    return static_cast<std::int16_t>(std::clamp(v, -32768.0f, 32767.0f));
}

class StreamBase : public StreamSource {
  public:
    StreamBase(bool loop, int out_rate)
        : loop_(loop), out_rate_(out_rate > 0 ? out_rate : 44100) {}
    ~StreamBase() override { stop_and_join(); }

    int pull(std::int16_t* out, int frames) override {
        if (frames <= 0) return 0;
        const auto w = write_frames_.load(std::memory_order_acquire);
        const auto r = read_frames_.load(std::memory_order_relaxed);
        const std::uint64_t avail = w - r;
        const int n = static_cast<int>(std::min<std::uint64_t>(static_cast<std::uint64_t>(frames), avail));
        for (int i = 0; i < n; ++i) {
            const std::size_t idx = static_cast<std::size_t>((r + static_cast<std::uint64_t>(i)) % kRingFrames) * 2;
            out[i * 2] = ring_[idx];
            out[i * 2 + 1] = ring_[idx + 1];
        }
        std::memset(out + n * 2, 0, sizeof(std::int16_t) * static_cast<std::size_t>(frames - n) * 2);
        read_frames_.store(r + static_cast<std::uint64_t>(n), std::memory_order_release);
        return n;
    }
    bool finished() const override { return finished_.load(std::memory_order_acquire); }
    void request_stop() override { stop_.store(true, std::memory_order_release); }
    bool valid() const override { return valid_; }

  protected:
    virtual std::size_t decode_chunk(std::vector<float>& stereo, std::size_t max_frames) = 0;
    virtual void seek_start() = 0;

    void start_worker() {
        ring_.assign(kRingFrames * 2, 0);
        worker_ = std::thread([this] { run(); });
    }
    void invalidate() {
        valid_ = false;
        finished_.store(true, std::memory_order_release);
    }
    void stop_and_join() {
        stop_.store(true, std::memory_order_release);
        if (worker_.joinable()) worker_.join();
    }

    bool loop_ = false;
    int out_rate_ = 44100;
    std::uint32_t src_rate_ = 44100;

  private:
    void run() {
        const double step = static_cast<double>(src_rate_) / static_cast<double>(out_rate_);
        constexpr std::size_t kChunkSrc = 4096;
        std::vector<float> stereo;
        std::vector<float> combined;
        std::vector<std::int16_t> outbuf;
        std::uint64_t base = 0;
        double next_pos = 0.0;
        float prev_l = 0.0f, prev_r = 0.0f;
        bool have_prev = false;
        for (;;) {
            if (stop_.load(std::memory_order_acquire)) break;
            const std::size_t frames = decode_chunk(stereo, kChunkSrc);
            if (frames == 0) {
                if (base == 0) {
                    finished_.store(true, std::memory_order_release);
                    break;
                }
                if (have_prev) {
                    std::vector<std::int16_t> tail;
                    while (next_pos < static_cast<double>(base)) {
                        if (stop_.load(std::memory_order_acquire)) break;
                        tail.push_back(to_s16(prev_l));
                        tail.push_back(to_s16(prev_r));
                        next_pos += step;
                    }
                    push_frames(tail);
                }
                if (loop_) {
                    seek_start();
                    base = 0;
                    next_pos = 0.0;
                    prev_l = prev_r = 0.0f;
                    have_prev = false;
                    continue;
                }
                finished_.store(true, std::memory_order_release);
                break;
            }
            const std::size_t prefix = have_prev ? 1 : 0;
            const std::size_t total = frames + prefix;
            combined.assign(total * 2, 0.0f);
            if (prefix) {
                combined[0] = prev_l;
                combined[1] = prev_r;
            }
            for (std::size_t i = 0; i < frames; ++i) {
                combined[(i + prefix) * 2] = stereo[i * 2];
                combined[(i + prefix) * 2 + 1] = stereo[i * 2 + 1];
            }
            const std::uint64_t first_abs = base - static_cast<std::uint64_t>(prefix);
            outbuf.clear();
            for (;;) {
                const double p = next_pos < static_cast<double>(first_abs)
                                     ? static_cast<double>(first_abs)
                                     : next_pos;
                const std::size_t i = static_cast<std::size_t>(p - static_cast<double>(first_abs));
                if (i + 1 >= total) break;
                const float frac = static_cast<float>(p - std::floor(p));
                const float l = combined[i * 2] + (combined[(i + 1) * 2] - combined[i * 2]) * frac;
                const float r =
                    combined[i * 2 + 1] + (combined[(i + 1) * 2 + 1] - combined[i * 2 + 1]) * frac;
                outbuf.push_back(to_s16(l));
                outbuf.push_back(to_s16(r));
                next_pos += step;
            }
            prev_l = stereo[(frames - 1) * 2];
            prev_r = stereo[(frames - 1) * 2 + 1];
            have_prev = true;
            base += frames;
            push_frames(outbuf);
        }
    }

    void push_frames(const std::vector<std::int16_t>& frames) {
        const std::size_t count = frames.size() / 2;
        std::size_t done = 0;
        while (done < count) {
            if (stop_.load(std::memory_order_acquire)) return;
            const auto w = write_frames_.load(std::memory_order_relaxed);
            const auto r = read_frames_.load(std::memory_order_acquire);
            const std::size_t space = static_cast<std::size_t>(kRingFrames - (w - r));
            if (space == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }
            const std::size_t n = std::min(space, count - done);
            for (std::size_t i = 0; i < n; ++i) {
                const std::size_t idx = static_cast<std::size_t>((w + i) % kRingFrames) * 2;
                ring_[idx] = frames[(done + i) * 2];
                ring_[idx + 1] = frames[(done + i) * 2 + 1];
            }
            write_frames_.store(w + n, std::memory_order_release);
            done += n;
        }
    }

    std::vector<std::int16_t> ring_;
    std::atomic<std::uint64_t> read_frames_{0}, write_frames_{0};
    std::atomic<bool> finished_{false}, stop_{false};
    bool valid_ = true;
    std::thread worker_;
};

class WavStream final : public StreamBase {
  public:
    WavStream(std::shared_ptr<const gl::assets::Bytes> bytes, bool loop, int out_rate)
        : StreamBase(loop, out_rate), bytes_(std::move(bytes)) {
        if (!parse_header()) {
            invalidate();
            return;
        }
        start_worker();
    }
    ~WavStream() override { stop_and_join(); }

  private:
    bool parse_header() {
        const auto& d = *bytes_;
        if (d.size() < 12 || !tag_eq(d.data(), "RIFF") || !tag_eq(d.data() + 8, "WAVE")) return false;
        std::uint16_t format = 0, channels = 0, bits = 0;
        std::uint32_t rate = 0;
        bool have_fmt = false;
        std::size_t off = 12, data_off = 0, data_len = 0;
        while (off < d.size() && d.size() - off >= 8) {
            const std::uint8_t* c = d.data() + off;
            std::uint32_t csize = rd_u32(c + 4);
            const std::size_t body = off + 8;
            if (csize > d.size() - body) csize = static_cast<std::uint32_t>(d.size() - body);
            if (tag_eq(c, "fmt ")) {
                if (csize < 16) return false;
                format = rd_u16(d.data() + body);
                channels = rd_u16(d.data() + body + 2);
                rate = rd_u32(d.data() + body + 4);
                bits = rd_u16(d.data() + body + 14);
                if (format == 0xFFFE && csize >= 26) format = rd_u16(d.data() + body + 24);
                have_fmt = true;
            } else if (tag_eq(c, "data")) {
                data_off = body;
                data_len = csize;
            }
            off = body + csize + (csize & 1u);
        }
        if (!have_fmt || data_off == 0 || format != 1 || (channels != 1 && channels != 2) ||
            (bits != 8 && bits != 16) || rate == 0)
            return false;
        src_rate_ = rate;
        src_channels_ = channels;
        src_bits_ = bits;
        data_off_ = data_off;
        data_len_ = data_len;
        return true;
    }

    std::size_t decode_chunk(std::vector<float>& stereo, std::size_t max_frames) override {
        const auto& d = *bytes_;
        if (read_src_ >= data_len_) return 0;
        const std::size_t bytes_per_sample = static_cast<std::size_t>(src_bits_) / 8;
        const std::size_t frame_bytes = bytes_per_sample * src_channels_;
        const std::size_t max_by_bytes = (data_len_ - read_src_) / frame_bytes;
        const std::size_t frames = std::min(max_frames, max_by_bytes);
        stereo.assign(frames * 2, 0.0f);
        for (std::size_t f = 0; f < frames; ++f) {
            const std::size_t off = data_off_ + read_src_ + f * frame_bytes;
            float l = 0.0f, r = 0.0f;
            if (src_bits_ == 16) {
                l = static_cast<float>(static_cast<std::int16_t>(rd_u16(d.data() + off)));
                r = src_channels_ == 1
                        ? l
                        : static_cast<float>(static_cast<std::int16_t>(rd_u16(d.data() + off + 2)));
            } else {
                l = static_cast<float>((static_cast<int>(d[off]) - 128) * 256);
                r = src_channels_ == 1
                        ? l
                        : static_cast<float>((static_cast<int>(d[off + 1]) - 128) * 256);
            }
            stereo[f * 2] = l;
            stereo[f * 2 + 1] = r;
        }
        read_src_ += frames * frame_bytes;
        return frames;
    }

    void seek_start() override { read_src_ = 0; }

    std::shared_ptr<const gl::assets::Bytes> bytes_;
    std::uint16_t src_channels_ = 1, src_bits_ = 16;
    std::size_t data_off_ = 0, data_len_ = 0, read_src_ = 0;
};

class OggStream final : public StreamBase {
  public:
    OggStream(std::shared_ptr<const gl::assets::Bytes> bytes, bool loop, int out_rate)
        : StreamBase(loop, out_rate) {
        decoder_ = gl::assets::OggDecoder::open(std::move(bytes));
        if (!decoder_) {
            invalidate();
            return;
        }
        channels_ = decoder_->channels();
        src_rate_ = static_cast<std::uint32_t>(decoder_->sample_rate());
        if (channels_ <= 0 || src_rate_ == 0) {
            decoder_.reset();
            invalidate();
            return;
        }
        start_worker();
    }
    ~OggStream() override { stop_and_join(); }

  private:
    std::size_t decode_chunk(std::vector<float>& stereo, std::size_t max_frames) override {
        if (max_frames == 0) return 0;
        pcm_.assign(max_frames * static_cast<std::size_t>(channels_), 0);
        const int n = decoder_->read(pcm_.data(), static_cast<int>(max_frames));
        if (n <= 0) return 0;
        const std::size_t frames = static_cast<std::size_t>(n);
        stereo.assign(frames * 2, 0.0f);
        for (std::size_t i = 0; i < frames; ++i) {
            const std::size_t src = i * static_cast<std::size_t>(channels_);
            const float l = static_cast<float>(pcm_[src]);
            const float r = channels_ >= 2 ? static_cast<float>(pcm_[src + 1]) : l;
            stereo[i * 2] = l;
            stereo[i * 2 + 1] = r;
        }
        return frames;
    }

    void seek_start() override { decoder_->seek_start(); }

    std::unique_ptr<gl::assets::OggDecoder> decoder_;
    int channels_ = 0;
    std::vector<std::int16_t> pcm_;
};
} // namespace

std::shared_ptr<StreamSource> open_stream(
    std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat format, bool loop, int out_rate) {
    if (!bytes) return nullptr;
    switch (format) {
        case StreamFormat::wav: {
            auto wav = std::make_shared<WavStream>(std::move(bytes), loop, out_rate);
            if (!wav->valid()) return nullptr;
            return wav;
        }
        case StreamFormat::ogg: {
            auto ogg = std::make_shared<OggStream>(std::move(bytes), loop, out_rate);
            if (!ogg->valid()) return nullptr;
            return ogg;
        }
    }
    return nullptr;
}
} // namespace gl::audio
