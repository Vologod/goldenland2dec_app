# P8a Audio Core + SFX Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Дать порту реальный звук: декодировать WAV/OGG из `sounds.pak`, микшировать и воспроизводить one-shot SFX через SDL2, подключив скриптовый `D_PlaySound` (диалоговая озвучка `sounds/dialogs/...`).

**Architecture:** Декодеры форматов — в `assets` (SDL-free, `stb_vorbis`). Новый SDL-free слой `audio` — `SoundBank` (резолв имя→клип через `Loader`, кэш) и `Mixer` (голоса, gain, линейный ресемпл, lock-free SPSC команды). SDL-устройство — в `platform`. Проводка — в `tools/glgame`.

**Tech Stack:** C++20, CMake ≥3.20 + Ninja, SDL2 (уже есть), vendored `stb_vorbis` (public domain), doctest.

Research/spec: `docs/research/p8a-audio-core-sfx.md`, `docs/specs/2026-12-08-p8a-audio-core-sfx-design.md`, решение **D-119**.

## Global Constraints

- C++20, CMake ≥3.20 + Ninja. Компилятор цели — llvm-mingw/clang, флаги `-Wall -Wextra -Werror`.
- Слои только «вниз»: SDL **запрещён** в `assets`/`audio`; SDL только в `platform`/`tools`.
- `assets` не зависит от ОС; используют std + miniz/stb. Новых внешних зависимостей нет — только vendored `third_party/stb/stb_vorbis.c`.
- Тесты — doctest. Real-тесты `doctest::skip(!game_dir_available())`, main возвращает 77 без `GL_GAME_DIR`.
- Выход аудио: `S16SYS` interleaved, stereo; источники ресемплятся линейно к частоте устройства; mono↔stereo.
- `D_PlaySound(name)`: `name` — путь диалоговой озвучки (напр. `Gmansut\v_hranilishe.ogg`); резолв относительно `sounds/dialogs/`.
- Коммиты — **только по явной просьбе пользователя** (`AGENTS.md`). Шаги «Commit» ниже выполнять лишь если пользователь просил коммитить; иначе пропускать.
- Документы — UTF-8 без BOM; не писать через PowerShell here-string; проверять `nul=0`.

---

### Task 1: `AudioClip` + WAV PCM-декодер

**Files:**
- Create: `src/assets/include/gl/assets/audio_clip.hpp`
- Create: `src/assets/src/decode_wav.cpp`
- Create: `tests/assets/test_audio_decode.cpp`
- Modify: `CMakeLists.txt` (добавить источник в `gl_assets`)
- Modify: `tests/assets/CMakeLists.txt` (добавить тест в `gl_assets_tests`)

**Interfaces:**
- Produces: `gl::assets::AudioClip { uint32 sample_rate; uint16 channels; vector<int16_t> samples; size_t frame_count() const; }`
- Produces: `gl::Result<AudioClip> gl::assets::decode_wav(std::span<const uint8_t>)`
- Produces: `gl::Result<AudioClip> gl::assets::decode_ogg(std::span<const uint8_t>)` (объявлен здесь, реализация — Task 2)

- [ ] **Step 1: Написать падающий тест WAV**

`tests/assets/test_audio_decode.cpp`:

```cpp
#include <doctest/doctest.h>
#include "gl/assets/audio_clip.hpp"
#include <cstdint>
#include <string>
#include <vector>

using namespace gl::assets;

namespace {
void put_u16(Bytes& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
void put_u32(Bytes& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
void put_tag(Bytes& b, const char* t) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(t[i]));
}
Bytes make_wav(std::uint16_t format, std::uint16_t channels, std::uint32_t rate,
               std::uint16_t bits, const Bytes& pcm) {
    Bytes b;
    put_tag(b, "RIFF");
    put_u32(b, static_cast<std::uint32_t>(36 + pcm.size()));
    put_tag(b, "WAVE");
    put_tag(b, "fmt ");
    put_u32(b, 16);
    put_u16(b, format);
    put_u16(b, channels);
    put_u32(b, rate);
    put_u32(b, rate * channels * (bits / 8));
    put_u16(b, static_cast<std::uint16_t>(channels * (bits / 8)));
    put_u16(b, bits);
    put_tag(b, "data");
    put_u32(b, static_cast<std::uint32_t>(pcm.size()));
    b.insert(b.end(), pcm.begin(), pcm.end());
    return b;
}
} // namespace

TEST_CASE("decode_wav reads PCM16 mono") {
    Bytes pcm;
    put_u16(pcm, 1000);
    put_u16(pcm, static_cast<std::uint16_t>(static_cast<std::int16_t>(-2000)));
    const Bytes wav = make_wav(1, 1, 44100, 16, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->channels == 1);
    CHECK(clip->sample_rate == 44100);
    CHECK(clip->frame_count() == 2);
    CHECK(clip->samples[0] == 1000);
    CHECK(clip->samples[1] == -2000);
}

TEST_CASE("decode_wav reads PCM16 stereo") {
    Bytes pcm;
    put_u16(pcm, 100); put_u16(pcm, 200);
    put_u16(pcm, 300); put_u16(pcm, 400);
    const Bytes wav = make_wav(1, 2, 22050, 16, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->channels == 2);
    CHECK(clip->sample_rate == 22050);
    CHECK(clip->frame_count() == 2);
    CHECK(clip->samples[3] == 400);
}

TEST_CASE("decode_wav converts unsigned PCM8 to signed") {
    Bytes pcm{128, 129, 127};
    const Bytes wav = make_wav(1, 1, 8000, 8, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->samples[0] == 0);
    CHECK(clip->samples[1] == 256);
    CHECK(clip->samples[2] == -256);
}

TEST_CASE("decode_wav rejects non-RIFF and non-PCM") {
    Bytes junk{'N', 'O', 'P', 'E', 0, 0, 0, 0, 'W', 'A', 'V', 'E'};
    CHECK_FALSE(decode_wav(junk).has_value());
    Bytes pcm;
    put_u16(pcm, 1);
    const Bytes adpcm = make_wav(2, 1, 44100, 16, pcm);
    CHECK_FALSE(decode_wav(adpcm).has_value());
}
```

- [ ] **Step 2: Добавить тест в сборку и убедиться, что падает**

В `tests/assets/CMakeLists.txt` в список `add_executable(gl_assets_tests ...)` добавить строку `test_audio_decode.cpp`. В `CMakeLists.txt` (root) пока ничего.

Run:

```powershell
$tools="I:\goldenland2dec\.local\toolchains"; $env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build 2>&1 | Select-Object -Last 30
```

Expected: компиляция падает — `gl/assets/audio_clip.hpp` не найден.

- [ ] **Step 3: Создать `audio_clip.hpp`**

```cpp
#pragma once
#include "gl/assets/result.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace gl::assets {
struct AudioClip {
    std::uint32_t sample_rate = 0;
    std::uint16_t channels = 0;
    std::vector<std::int16_t> samples;
    std::size_t frame_count() const {
        return channels == 0 ? 0 : samples.size() / channels;
    }
};

Result<AudioClip> decode_wav(std::span<const std::uint8_t> data);
Result<AudioClip> decode_ogg(std::span<const std::uint8_t> data);
} // namespace gl::assets
```

- [ ] **Step 4: Реализовать `decode_wav.cpp`**

```cpp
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
        if (body + chunk_size > data.size()) chunk_size = static_cast<std::uint32_t>(data.size() - body);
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
```

В root `CMakeLists.txt` в список `add_library(gl_assets STATIC ...)` добавить `src/assets/src/decode_wav.cpp`.

- [ ] **Step 5: Собрать и прогнать тест**

```powershell
cmake --build build
build\bin\gl_assets_tests.exe --test-case="*decode_wav*"
```

Expected: PASS (4 test cases).

- [ ] **Step 6: Commit** (только по явной просьбе)

```powershell
git add src/assets/include/gl/assets/audio_clip.hpp src/assets/src/decode_wav.cpp tests/assets/test_audio_decode.cpp tests/assets/CMakeLists.txt CMakeLists.txt
git commit -m "feat: add audio clip type and WAV PCM decoder"
```

---

### Task 2: OGG Vorbis-декодер (`stb_vorbis`)

**Files:**
- Create: `third_party/stb/stb_vorbis.c` (vendored, без правок)
- Create: `src/assets/src/decode_ogg.cpp`
- Create: `tests/assets/test_audio_real.cpp`
- Modify: `CMakeLists.txt` (источники `gl_assets`, `-w` для stb_vorbis.c)
- Modify: `tests/assets/CMakeLists.txt` (добавить `test_audio_real.cpp` в `gl_assets_real_tests`)

**Interfaces:**
- Consumes: `AudioClip`, `decode_ogg` (объявление из Task 1).
- Produces: реализация `decode_ogg`; real-тест.

- [ ] **Step 1: Вендорить stb_vorbis**

```powershell
$dst="third_party/stb/stb_vorbis.c"
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/nothings/stb/master/stb_vorbis.c" -OutFile $dst
(Get-FileHash $dst -Algorithm SHA256).Hash
```

Expected: файл скачан (~ несколько сот KB). Записать SHA-256 в `docs/research/p8a-audio-core-sfx.md` (Task 6). Файл не редактировать.

- [ ] **Step 2: Написать падающий real-тест**

`tests/assets/test_audio_real.cpp`:

```cpp
#include "gl/assets/audio_clip.hpp"
#include "gl/assets/vfs.hpp"
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>

using namespace gl::assets;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }
} // namespace

TEST_CASE("audio real: decodes wav and ogg from archives" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    auto wav_bytes = vfs->read("sounds/sunduk.wav");
    REQUIRE(wav_bytes.has_value());
    auto wav = decode_wav(wav_bytes.value());
    REQUIRE(wav.has_value());
    CHECK(wav->sample_rate == 44100);
    CHECK(wav->channels == 1);
    CHECK(wav->frame_count() > 0);

    auto ogg_bytes = vfs->read("music/gl06.ogg");
    REQUIRE(ogg_bytes.has_value());
    auto ogg = decode_ogg(ogg_bytes.value());
    REQUIRE(ogg.has_value());
    CHECK(ogg->sample_rate > 0);
    CHECK((ogg->channels == 1 || ogg->channels == 2));
    CHECK(ogg->frame_count() > 0);

    auto voice_bytes = vfs->read("sounds/dialogs/gmansut/da.ogg");
    REQUIRE(voice_bytes.has_value());
    auto voice = decode_ogg(voice_bytes.value());
    REQUIRE(voice.has_value());
    CHECK(voice->frame_count() > 0);
}

TEST_CASE("audio real: decode_ogg rejects garbage") {
    const std::uint8_t junk[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    CHECK_FALSE(decode_ogg(std::span<const std::uint8_t>(junk, 16)).has_value());
}
```

Добавить `test_audio_real.cpp` в `add_executable(gl_assets_real_tests ...)` в `tests/assets/CMakeLists.txt`.

- [ ] **Step 3: Убедиться, что падает (нет `decode_ogg`)**

```powershell
cmake --build build 2>&1 | Select-Object -Last 20
```

Expected: ошибка линковки/компиляции — `decode_ogg` не определён.

- [ ] **Step 4: Реализовать `decode_ogg.cpp`**

```cpp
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
```

Root `CMakeLists.txt`: в `add_library(gl_assets STATIC ...)` добавить
`src/assets/src/decode_ogg.cpp` и `third_party/stb/stb_vorbis.c`; сразу после
`add_library(...)` добавить:

```cmake
set_source_files_properties(third_party/stb/stb_vorbis.c PROPERTIES COMPILE_FLAGS "-w")
```

(тулчейн GCC/Clang; для MSVC не актуально).

- [ ] **Step 5: Собрать и проверить unit + real**

```powershell
cmake --build build
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_assets_tests.exe --test-case="*decode_ogg*,*decode_wav*"
build\bin\gl_assets_real_tests.exe --test-case="*audio real*"
```

Expected: unit PASS; real PASS (WAV+OGG+диалог декодируются).

- [ ] **Step 6: Commit** (только по явной просьбе)

```powershell
git add third_party/stb/stb_vorbis.c src/assets/src/decode_ogg.cpp tests/assets/test_audio_real.cpp tests/assets/CMakeLists.txt CMakeLists.txt
git commit -m "feat: add Ogg Vorbis decoder via vendored stb_vorbis"
```

---

### Task 3: слой `audio` + `SoundBank` (резолв и кэш)

**Files:**
- Create: `src/audio/CMakeLists.txt`
- Create: `src/audio/include/gl/audio/sound_bank.hpp`
- Create: `src/audio/src/sound_bank.cpp`
- Create: `tests/audio/test_main.cpp`
- Create: `tests/audio/test_sound_bank.cpp`
- Create: `tests/audio/CMakeLists.txt`
- Modify: `CMakeLists.txt` (root: `add_subdirectory(src/audio)` до `src/platform`; `add_subdirectory(tests/audio)`)

**Interfaces:**
- Consumes: `gl::assets::{AudioClip, Bytes, Result, decode_wav, decode_ogg, normalize_virtual_path}`.
- Produces: `gl::audio::SoundBank`:
  `using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;`
  `explicit SoundBank(Loader); std::shared_ptr<const gl::assets::AudioClip> get(std::string_view name);`

- [ ] **Step 1: Написать падающие тесты `SoundBank`**

`tests/audio/test_main.cpp`:

```cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
```

`tests/audio/test_sound_bank.cpp`:

```cpp
#include <doctest/doctest.h>
#include "gl/audio/sound_bank.hpp"
#include <cstdint>
#include <map>
#include <memory>
#include <string>

using namespace gl::audio;
using gl::assets::Bytes;

namespace {
void put_u16(Bytes& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
void put_u32(Bytes& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
void put_tag(Bytes& b, const char* t) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(t[i]));
}
Bytes one_sample_wav() {
    Bytes b;
    put_tag(b, "RIFF"); put_u32(b, 40); put_tag(b, "WAVE");
    put_tag(b, "fmt "); put_u32(b, 16); put_u16(b, 1); put_u16(b, 1);
    put_u32(b, 44100); put_u32(b, 88200); put_u16(b, 2); put_u16(b, 16);
    put_tag(b, "data"); put_u32(b, 2); put_u16(b, 1111);
    return b;
}
} // namespace

TEST_CASE("sound bank resolves an explicit archive path") {
    auto wav = one_sample_wav();
    auto loader = [&](std::string_view path) -> gl::Result<Bytes> {
        if (path == "sounds/ui/click.wav") return wav;
        return gl::Error{gl::ErrorCode::io, std::string("missing ") + std::string(path)};
    };
    SoundBank bank(loader);
    auto clip = bank.get("sounds/ui/click.wav");
    REQUIRE(clip != nullptr);
    CHECK(clip->samples.size() == 1);
    CHECK(clip->samples[0] == 1111);
}

TEST_CASE("sound bank prefixes dialog paths and tries .wav then .ogg") {
    auto wav = one_sample_wav();
    std::vector<std::string> attempted;
    auto loader = [&](std::string_view path) -> gl::Result<Bytes> {
        attempted.emplace_back(path);
        if (path == "sounds/dialogs/gmansut/da.wav") return wav;
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    SoundBank bank(loader);
    auto clip = bank.get("Gmansut\\da");
    REQUIRE(clip != nullptr);
    REQUIRE(!attempted.empty());
    CHECK(attempted.front() == "sounds/dialogs/gmansut/da.wav");
    CHECK(bank.get("Gmansut\\da") == clip); // кэш
}

TEST_CASE("sound bank keeps extension when present and caches misses") {
    int calls = 0;
    auto loader = [&](std::string_view) -> gl::Result<Bytes> {
        ++calls;
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    SoundBank bank(loader);
    CHECK(bank.get("Gmansut\\nope.ogg") == nullptr);
    const int after_first = calls;
    CHECK(bank.get("Gmansut\\nope.ogg") == nullptr);
    CHECK(calls == after_first); // miss закэширован
}
```

- [ ] **Step 2: CMake и убедиться, что падает**

`src/audio/CMakeLists.txt`:

```cmake
add_library(gl_audio STATIC
    src/sound_bank.cpp
)
target_include_directories(gl_audio PUBLIC include)
target_link_libraries(gl_audio PUBLIC gl_assets)
gl_enable_warnings(gl_audio)
```

`tests/audio/CMakeLists.txt`:

```cmake
add_executable(gl_audio_tests
    test_main.cpp
    test_sound_bank.cpp
)
target_include_directories(gl_audio_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_audio_tests PRIVATE gl_audio)
gl_enable_warnings(gl_audio_tests)
add_test(NAME gl_audio_tests COMMAND gl_audio_tests)
```

Root `CMakeLists.txt`: после `add_library(gl_assets ...)`/`gl_enable_warnings(gl_assets)` и `include(cmake/SDL2.cmake)` добавить `add_subdirectory(src/audio)` **перед** `add_subdirectory(src/platform)`. В блоке `if (GL_BUILD_TESTS)` добавить `add_subdirectory(tests/audio)`.

Run: `cmake --build build` → падает, нет `gl/audio/sound_bank.hpp`.

- [ ] **Step 3: Реализовать `sound_bank.hpp`**

```cpp
#pragma once
#include "gl/assets/audio_clip.hpp"
#include "gl/assets/bytes.hpp"
#include "gl/assets/result.hpp"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace gl::audio {
class SoundBank {
  public:
    using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view name)>;

    explicit SoundBank(Loader loader = {});

    // Возвращает клип или nullptr (нет файла/ошибка декода/нет loader).
    std::shared_ptr<const gl::assets::AudioClip> get(std::string_view name);
    void clear();

  private:
    Loader loader_;
    std::map<std::string, std::shared_ptr<const gl::assets::AudioClip>, std::less<>> cache_;
};
} // namespace gl::audio
```

- [ ] **Step 4: Реализовать `sound_bank.cpp`**

```cpp
#include "gl/audio/sound_bank.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/log.hpp"
#include <string>
#include <vector>

namespace gl::audio {
namespace {
bool has_audio_ext(std::string_view path) {
    if (path.size() >= 4) {
        const std::string_view ext = path.substr(path.size() - 4);
        if (ext == ".wav" || ext == ".ogg") return true;
    }
    return false;
}
std::vector<std::string> candidates(const std::string& normalized) {
    std::string base;
    if (normalized.rfind("sounds/", 0) == 0 || normalized.rfind("music/", 0) == 0)
        base = normalized;
    else
        base = "sounds/dialogs/" + normalized;
    if (has_audio_ext(base)) return {base};
    if (base.size() >= 4) {
        const std::string ext = base.substr(base.size() - 4);
        if (ext == ".mp3") return {base};
    }
    return {base + ".wav", base + ".ogg"};
}
} // namespace

SoundBank::SoundBank(Loader loader) : loader_(std::move(loader)) {}

void SoundBank::clear() { cache_.clear(); }

std::shared_ptr<const gl::assets::AudioClip> SoundBank::get(std::string_view name) {
    const std::string key = gl::assets::normalize_virtual_path(name);
    if (const auto it = cache_.find(key); it != cache_.end()) return it->second;
    if (!loader_) {
        cache_.emplace(key, nullptr);
        return nullptr;
    }
    for (const std::string& candidate : candidates(key)) {
        auto bytes = loader_(candidate);
        if (!bytes) continue;
        gl::Result<gl::assets::AudioClip> clip = has_audio_ext(candidate) &&
                                                        candidate.substr(candidate.size() - 4) == ".ogg"
                                                    ? gl::assets::decode_ogg(bytes.value())
                                                    : gl::assets::decode_wav(bytes.value());
        if (!clip) {
            gl::log(gl::LogLevel::warning,
                    "audio: cannot decode '" + candidate + "': " + clip.error().message);
            cache_.emplace(key, nullptr);
            return nullptr;
        }
        auto stored = std::make_shared<const gl::assets::AudioClip>(std::move(clip.value()));
        cache_.emplace(key, stored);
        return stored;
    }
    gl::log(gl::LogLevel::warning, "audio: sound not found: " + key);
    cache_.emplace(key, nullptr);
    return nullptr;
}
} // namespace gl::audio
```

- [ ] **Step 5: Собрать и прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe
```

Expected: PASS (3 test cases).

- [ ] **Step 6: Commit** (только по явной просьбе)

```powershell
git add src/audio tests/audio CMakeLists.txt
git commit -m "feat: add audio SoundBank with name resolution and cache"
```

---

### Task 4: `Mixer` (голоса, gain, ресемпл, SPSC)

**Files:**
- Create: `src/audio/include/gl/audio/mixer.hpp`
- Create: `src/audio/src/mixer.cpp`
- Create: `tests/audio/test_mixer.cpp`
- Modify: `src/audio/CMakeLists.txt` (источник `src/mixer.cpp`)
- Modify: `tests/audio/CMakeLists.txt` (добавить `test_mixer.cpp`)

**Interfaces:**
- Consumes: `gl::assets::AudioClip`.
- Produces: `gl::audio::Mixer`:
  `void set_output(int sample_rate, int channels);`
  `void set_master_volume(float v);`
  `void play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain = 1.0f);`
  `void mix(std::int16_t* out, int frames);`

- [ ] **Step 1: Написать падающие тесты `Mixer`**

`tests/audio/test_mixer.cpp`:

```cpp
#include <doctest/doctest.h>
#include "gl/audio/mixer.hpp"
#include <cstdint>
#include <memory>
#include <vector>

using namespace gl::audio;
using gl::assets::AudioClip;

namespace {
std::shared_ptr<const AudioClip> make_clip(std::uint32_t rate, std::uint16_t channels,
                                           std::vector<std::int16_t> samples) {
    auto clip = std::make_shared<AudioClip>();
    clip->sample_rate = rate;
    clip->channels = channels;
    clip->samples = std::move(samples);
    return clip;
}
std::vector<std::int16_t> run(Mixer& mixer, int frames) {
    std::vector<std::int16_t> out(static_cast<std::size_t>(frames) * 2, 0);
    mixer.mix(out.data(), frames);
    return out;
}
} // namespace

TEST_CASE("mixer plays a mono clip on both channels") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.play(make_clip(44100, 1, {1000, 1000, 1000}), 1.0f);
    auto out = run(mixer, 2);
    CHECK(out[0] == 1000);
    CHECK(out[1] == 1000);
    CHECK(out[2] == 1000);
    CHECK(out[3] == 1000);
    auto rest = run(mixer, 4);
    CHECK(rest[0] == 1000); // кадр 3
    CHECK(rest[2] == 0);    // клип закончился
}

TEST_CASE("mixer sums voices and applies gain") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.play(make_clip(44100, 1, {1000}), 1.0f);
    mixer.play(make_clip(44100, 1, {2000}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 3000);

    Mixer g;
    g.set_output(44100, 2);
    g.play(make_clip(44100, 1, {1000}), 0.5f);
    auto go = run(g, 1);
    CHECK(go[0] == 500);
}

TEST_CASE("mixer clamps and applies master volume") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_master_volume(0.5f);
    mixer.play(make_clip(44100, 1, {30000}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 15000);

    Mixer loud;
    loud.set_output(44100, 2);
    loud.play(make_clip(44100, 1, {30000}), 1.0f);
    loud.play(make_clip(44100, 1, {30000}), 1.0f);
    auto lo = run(loud, 1);
    CHECK(lo[0] == 32767);
}

TEST_CASE("mixer resamples by stepping the source cursor") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    mixer.play(make_clip(44100, 1, {100, 200, 300, 400, 500}), 1.0f);
    auto out = run(mixer, 2);
    CHECK(out[0] == 100);   // pos 0
    CHECK(out[2] == 300);   // pos 2.0 после шага 2.0
}
```

- [ ] **Step 2: CMake и убедиться, что падает**

Добавить `src/mixer.cpp` в `src/audio/CMakeLists.txt` и `test_mixer.cpp` в `tests/audio/CMakeLists.txt`. Run `cmake --build build` → нет `gl/audio/mixer.hpp`.

- [ ] **Step 3: Реализовать `mixer.hpp`**

```cpp
#pragma once
#include "gl/assets/audio_clip.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace gl::audio {
class Mixer {
  public:
    void set_output(int sample_rate, int channels);
    void set_master_volume(float v);
    void play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain = 1.0f);
    void mix(std::int16_t* out, int frames);

  private:
    struct Command {
        std::shared_ptr<const gl::assets::AudioClip> clip;
        float gain = 1.0f;
    };
    struct Voice {
        std::shared_ptr<const gl::assets::AudioClip> clip;
        double pos = 0.0;
        float gain = 1.0f;
        std::uint64_t order = 0;
        bool active = false;
    };
    static constexpr int kQueueCapacity = 256;
    static constexpr int kMaxVoices = 32;

    void drain_commands();
    void start_command(const Command& command);
    void start_voice(const std::shared_ptr<const gl::assets::AudioClip>& clip, float gain);

    std::array<Command, kQueueCapacity> queue_{};
    std::atomic<int> head_{0};
    std::atomic<int> tail_{0};
    std::array<Voice, kMaxVoices> voices_{};
    std::uint64_t next_order_ = 0;
    std::atomic<int> out_rate_{44100};
    std::atomic<int> out_channels_{2};
    std::atomic<float> master_{1.0f};
};
} // namespace gl::audio
```

- [ ] **Step 4: Реализовать `mixer.cpp`**

```cpp
#include "gl/audio/mixer.hpp"
#include <algorithm>
#include <cmath>

namespace gl::audio {
namespace {
float sample_at(const gl::assets::AudioClip& clip, std::size_t frame, int channel) {
    const std::size_t frames = clip.frame_count();
    if (frame >= frames) return 0.0f;
    const std::size_t index = frame * clip.channels +
                              (clip.channels == 1 ? 0 : static_cast<std::size_t>(channel));
    return static_cast<float>(clip.samples[index]);
}
float interpolate(const gl::assets::AudioClip& clip, double pos, int out_channel, int out_channels) {
    const auto base = static_cast<std::size_t>(pos);
    const float frac = static_cast<float>(pos - static_cast<double>(base));
    if (clip.channels == 1) {
        const float a = sample_at(clip, base, 0);
        const float b = sample_at(clip, base + 1, 0);
        return a + (b - a) * frac;
    }
    if (out_channels == 1) {
        const float l0 = sample_at(clip, base, 0), l1 = sample_at(clip, base + 1, 0);
        const float r0 = sample_at(clip, base, 1), r1 = sample_at(clip, base + 1, 1);
        const float l = l0 + (l1 - l0) * frac;
        const float r = r0 + (r1 - r0) * frac;
        return (l + r) * 0.5f;
    }
    const float s0 = sample_at(clip, base, out_channel);
    const float s1 = sample_at(clip, base + 1, out_channel);
    return s0 + (s1 - s0) * frac;
}
std::int16_t clamp16(float value) {
    if (value > 32767.0f) return 32767;
    if (value < -32768.0f) return -32768;
    return static_cast<std::int16_t>(std::lround(value));
}
} // namespace

void Mixer::set_output(int sample_rate, int channels) {
    out_rate_.store(sample_rate > 0 ? sample_rate : 44100, std::memory_order_relaxed);
    out_channels_.store(channels > 0 ? channels : 2, std::memory_order_relaxed);
}
void Mixer::set_master_volume(float v) {
    master_.store(std::clamp(v, 0.0f, 1.0f), std::memory_order_relaxed);
}

void Mixer::play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain) {
    if (!clip || clip->frame_count() == 0) return;
    const int head = head_.load(std::memory_order_relaxed);
    const int next = (head + 1) % kQueueCapacity;
    if (next == tail_.load(std::memory_order_acquire)) return; // очередь заполнена — дроп
    queue_[head].clip = std::move(clip);
    queue_[head].gain = gain;
    head_.store(next, std::memory_order_release);
}

void Mixer::drain_commands() {
    int tail = tail_.load(std::memory_order_relaxed);
    while (tail != head_.load(std::memory_order_acquire)) {
        start_command(queue_[tail]);
        queue_[tail].clip.reset();
        tail = (tail + 1) % kQueueCapacity;
        tail_.store(tail, std::memory_order_release);
    }
}

void Mixer::start_command(const Command& command) {
    if (command.clip) start_voice(command.clip, command.gain);
}

void Mixer::start_voice(const std::shared_ptr<const gl::assets::AudioClip>& clip, float gain) {
    int slot = -1;
    for (int i = 0; i < kMaxVoices; ++i) {
        if (!voices_[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        std::uint64_t oldest = UINT64_MAX;
        for (int i = 0; i < kMaxVoices; ++i) {
            if (voices_[i].order < oldest) { oldest = voices_[i].order; slot = i; }
        }
    }
    Voice& voice = voices_[slot];
    voice.clip = clip;
    voice.pos = 0.0;
    voice.gain = gain;
    voice.order = next_order_++;
    voice.active = true;
}

void Mixer::mix(std::int16_t* out, int frames) {
    drain_commands();
    const int out_channels = out_channels_.load(std::memory_order_relaxed);
    const int out_rate = out_rate_.load(std::memory_order_relaxed);
    const float master = master_.load(std::memory_order_relaxed);
    for (int frame = 0; frame < frames; ++frame) {
        float accum[2] = {0.0f, 0.0f};
        for (Voice& voice : voices_) {
            if (!voice.active || !voice.clip) continue;
            const auto& clip = *voice.clip;
            const double step = static_cast<double>(clip.sample_rate) / out_rate;
            for (int ch = 0; ch < out_channels; ++ch)
                accum[ch] += interpolate(clip, voice.pos, ch, out_channels) * voice.gain * master;
            voice.pos += step;
            if (voice.pos >= static_cast<double>(clip.frame_count())) {
                voice.active = false;
                voice.clip.reset();
            }
        }
        for (int ch = 0; ch < out_channels; ++ch)
            out[static_cast<std::size_t>(frame) * out_channels + ch] = clamp16(accum[ch]);
    }
}
} // namespace gl::audio
```

- [ ] **Step 5: Собрать и прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*mixer*"
```

Expected: PASS (4 test cases).

- [ ] **Step 6: Commit** (только по явной просьбе)

```powershell
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp src/audio/CMakeLists.txt tests/audio/test_mixer.cpp tests/audio/CMakeLists.txt
git commit -m "feat: add audio mixer with voices, gain, and resampling"
```

---

### Task 5: `platform::AudioDevice` (SDL2)

**Files:**
- Create: `src/platform/include/gl/platform/audio_device.hpp`
- Create: `src/platform/src/audio_device.cpp`
- Modify: `src/platform/CMakeLists.txt` (источник + линк `gl_audio`)

**Interfaces:**
- Consumes: `gl::audio::Mixer`.
- Produces: `gl::platform::AudioDevice`:
  `static gl::Result<AudioDevice> open(gl::audio::Mixer& mixer);`
  move-constructible, non-copyable; `~AudioDevice()` закрывает.

- [ ] **Step 1: Реализовать `audio_device.hpp`**

```cpp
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
```

- [ ] **Step 2: Реализовать `audio_device.cpp`**

```cpp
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
```

`src/platform/CMakeLists.txt`: добавить `src/audio_device.cpp`, линковать `gl_audio`:

```cmake
add_library(gl_platform STATIC
    src/sdl_context.cpp
    src/audio_device.cpp
)
target_include_directories(gl_platform PUBLIC include)
target_link_libraries(gl_platform PUBLIC SDL2::SDL2 gl_audio)
gl_enable_warnings(gl_platform)
```

- [ ] **Step 3: Собрать (устройство не открываем в тестах)**

```powershell
cmake --build build
```

Expected: успешная сборка (линковка `gl_platform` видит `gl_audio`; порядок `add_subdirectory(src/audio)` до `src/platform`).

- [ ] **Step 4: Commit** (только по явной просьбе)

```powershell
git add src/platform/include/gl/platform/audio_device.hpp src/platform/src/audio_device.cpp src/platform/CMakeLists.txt
git commit -m "feat: add SDL2 audio device backend"
```

---

### Task 6: проводка в `glgame` + CLI + research + STATUS

**Files:**
- Modify: `tools/glgame/main.cpp` (Options, parse_args/help, члены `Game`, `boot`, `play_sound`)
- Modify: `tools/glgame/CMakeLists.txt` (линк `gl_audio`)
- Create: `docs/research/p8a-audio-core-sfx.md`
- Modify: `docs/STATUS.md` (секция P8a)
- Modify: `docs/PROJECT.md` (P8 статус — по завершении проверки)
- Modify: `docs/specs/2026-12-08-p8a-audio-core-sfx-design.md` при расхождении (после research)

**Interfaces:**
- Consumes: `SoundBank`, `Mixer`, `AudioDevice`, `GameVfs::read`.
- Produces: `D_PlaySound` реально играет диалоговую озвучку; CLI-флаги.

- [ ] **Step 1: Добавить поля в `Options`**

В `tools/glgame/main.cpp`, `struct Options` (рядом с `bool no_font = false;`):

```cpp
    bool no_audio = false;
    std::optional<std::string> play_sound;
    int master_volume = 100;
```

- [ ] **Step 2: Разобрать флаги и help**

В `parse_args` добавить ветки (рядом с `--no-font`), используя существующие
`next_value(arg, value)` / `parse_int(value, out)` и `ParseStatus::error`:

```cpp
        } else if (arg == "--no-audio") {
            options.no_audio = true;
        } else if (arg == "--play-sound") {
            if (!next_value(arg, value)) return ParseStatus::error;
            if (value.empty()) {
                std::fputs("glgame: --play-sound must not be empty\n", stderr);
                return ParseStatus::error;
            }
            options.play_sound = std::string(value);
        } else if (arg == "--master-volume") {
            if (!next_value(arg, value)) return ParseStatus::error;
            int volume = 0;
            if (!parse_int(value, volume)) {
                std::fprintf(stderr, "glgame: invalid --master-volume: %.*s\n",
                             static_cast<int>(value.size()), value.data());
                return ParseStatus::error;
            }
            options.master_volume = std::clamp(volume, 0, 100);
```

В help-блок добавить строки:

```cpp
        "  --no-audio           Disable audio output (CI/headless)\n"
        "  --play-sound <path>  Play one sound at startup (debug)\n"
        "  --master-volume <0..100>  Set master volume (default 100)\n"
```

- [ ] **Step 3: Добавить include и члены `Game`**

В шапку `main.cpp`:

```cpp
#include "gl/audio/mixer.hpp"
#include "gl/audio/sound_bank.hpp"
#include "gl/platform/audio_device.hpp"
```

В `class Game` (рядом с `std::unique_ptr<DialogContext> dialog_;`, порядок важен: mixer раньше device):

```cpp
    std::unique_ptr<gl::audio::Mixer> mixer_;
    std::unique_ptr<gl::audio::SoundBank> sound_bank_;
    std::optional<gl::platform::AudioDevice> audio_device_;
```

- [ ] **Step 4: Инициализация аудио в `boot()`**

В `boot()` после успешного `vfs_`-зависимого этапа (в конце `boot()`, перед `return 0;`) добавить:

```cpp
        init_audio();
```

И реализовать методы `Game`:

```cpp
    void init_audio() {
        if (options_.no_audio || screenshot_mode_) return;
        mixer_ = std::make_unique<gl::audio::Mixer>();
        mixer_->set_master_volume(static_cast<float>(options_.master_volume) / 100.0f);
        sound_bank_ = std::make_unique<gl::audio::SoundBank>(
            [this](std::string_view path) -> gl::Result<gl::assets::Bytes> { return vfs_.read(path); });
        auto device = gl::platform::AudioDevice::open(*mixer_);
        if (!device) {
            gl::log(gl::LogLevel::warning, "audio: disabled: " + device.error().message);
            mixer_.reset();
            sound_bank_.reset();
            return;
        }
        audio_device_.emplace(std::move(device.value()));
        if (options_.play_sound) play_sound_effect(*options_.play_sound);
    }

    void play_sound_effect(std::string_view name) {
        if (!mixer_ || !sound_bank_) {
            gl::log(gl::LogLevel::debug, "script sound: " + std::string(name));
            return;
        }
        if (auto clip = sound_bank_->get(name)) mixer_->play(std::move(clip));
    }
```

- [ ] **Step 5: Заменить заглушку `play_sound`**

В функции, создающей `DialogContext` (около `tools/glgame/main.cpp:1705`), заменить:

```cpp
        context->host.services().play_sound = [](std::string_view name) {
            gl::log(gl::LogLevel::debug, "script sound: " + std::string(name));
        };
```

на:

```cpp
        context->host.services().play_sound = [this](std::string_view name) {
            play_sound_effect(name);
        };
```

- [ ] **Step 6: Линк `gl_audio`**

`tools/glgame/CMakeLists.txt`: добавить `gl_audio` в `target_link_libraries(glgame PRIVATE ...)`.

- [ ] **Step 7: Собрать и прогнать focused + real audio**

```powershell
cmake --build build
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_assets_tests.exe --test-case="*decode_wav*"
build\bin\gl_assets_real_tests.exe --test-case="*audio real*"
build\bin\gl_audio_tests.exe
build\bin\glgame.exe --help | Select-String -- "--no-audio","--play-sound","--master-volume"
```

Expected: сборка ок; тесты PASS; help содержит новые флаги.

- [ ] **Step 8: Research-документ**

Создать `docs/research/p8a-audio-core-sfx.md` с фактами (указать файл, SHA-256, RVA/offset, инструмент):
- `dare.dll` SHA-256, импорты `Client.dll` (`DARE_*`), что это за движок.
- `D_PlaySound` (`Server.dll` `0x3fcec`, `FUN_1404345c`): снимает `.xxx`, хранит имя без префикса.
- Реальные аргументы из `.cs` (`scripts/dialogs/zlato_czen_1/l28.p147_gmansut.d147.age.cs`): `Gmansut\v_hranilishe.ogg`; файл `sounds/dialogs/gmansut/...ogg`.
- `Client.dll` строки: `sounds\dialogs\%s.wav`, `sounds\ui\...` (без расширения), `music\*.ogg`.
- Форматы: WAV PCM16 mono 44100 (`sounds/sunduk.wav`), OGG Vorbis (`music/gl06.ogg`); `sounds.pak` = 915 WAV + 942 OGG; `music.pak` = 21 OGG.
- `BLK_SENV` (для P8b): 3 строки (`music\...`, day/night ambience) + записи позиционных источников.
- Вендор `stb_vorbis.c` SHA-256.
- Вывод: резолв `sounds/dialogs/` подтверждён; порядок расширений — правило P8a.

- [ ] **Step 9: Обновить `docs/STATUS.md`**

Добавить секцию вверху (после заголовка):

```markdown
## P8a — Audio core + SFX (in progress 2026-12-08)

- **Задача:** SDL audio device, WAV/OGG декодеры, миксер, SoundBank,
  проводка `D_PlaySound` (диалоговая озвучка `sounds/dialogs/`),
  CLI `--no-audio`/`--play-sound`/`--master-volume`.
- **Spec/plan/research:** `docs/specs/2026-12-08-p8a-audio-core-sfx-design.md`,
  `docs/plans/2026-12-08-p8a-audio-core-sfx.md`,
  `docs/research/p8a-audio-core-sfx.md`; **D-119**.
- **Критерии:** unit декодеров/микшера/bank; real WAV+OGG; focused
  glgame help; полный `ctest` с `GL_GAME_DIR`; manual gate (пользователь).
- **Проверка:** (заполнить фактическим выводом команд).
- **Статус:** (заполнить).
```

- [ ] **Step 10: Полный `ctest` с `GL_GAME_DIR`**

```powershell
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: все тесты зелёные (число — фактическое; зафиксировать в STATUS).

- [ ] **Step 11: Commit** (только по явной просьбе)

```powershell
git add tools/glgame/main.cpp tools/glgame/CMakeLists.txt docs/research/p8a-audio-core-sfx.md docs/STATUS.md docs/PROJECT.md
git commit -m "feat: wire D_PlaySound dialog audio in glgame"
```

---

## Self-Review (проверено автором плана)

- **Spec coverage:** декодеры WAV/OGG (Task 1–2), SoundBank/резолв (Task 3),
  Mixer/SPSC/ресемпл (Task 4), SDL device (Task 5), проводка + CLI + research
  + STATUS (Task 6). Декларации/границы P8b–P8d — вне плана, как в spec §2.
- **Placeholders:** нет TBD/TODO; код приведён. Числовые опции используют
  существующие `next_value`/`parse_int`/`ParseStatus` из `glgame`.
- **Type consistency:** `AudioClip`, `decode_wav/decode_ogg`,
  `SoundBank::Loader/Loader→Result<Bytes>`, `SoundBank::get→shared_ptr`,
  `Mixer::{set_output,set_master_volume,play,mix}`, `AudioDevice::open→Result`
  совпадают между задачами и spec.
- **Порядок CMake:** `add_subdirectory(src/audio)` строго до `src/platform`
  (platform линкует `gl_audio`).
