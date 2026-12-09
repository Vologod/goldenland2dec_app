# P8b Music + Day/Night Ambient Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Воспроизводить музыку уровня (стриминговый OGG, луп) и день/ночь эмбиент (WAV-лупы, переключение по дню/ночи с фейдом) из `BLK_SENV`, с громкостями/фейдом из конфига, как в оригинале.

**Architecture:** `assets` экспонирует `LvlEnvironment` из `BLK_SENV`. SDL-free `audio`: потоковый `AudioStream` (стек `StreamSource`; worker-поток декодирует OGG/WAV, ресемплит к частоте устройства и наполняет SPSC-кольцо, аудио-поток только копирует), расширенный `Mixer` (stream-голоса, луп sample, handles/`stop`/`set_gain`-фейд, retired-очередь), `Soundscape`-контроллер. `glgame` читает `gv_sound_*`, применяет env при загрузке уровня/сейва и переключает день/ночь.

**Tech Stack:** C++20, CMake+Ninja, SDL2 (уже есть), vendored `stb_vorbis` (уже есть из P8a), doctest.

Research/spec: `docs/research/p8b-music-ambient.md`, `docs/specs/2026-12-09-p8b-music-ambient-design.md`, решение **D-120**.

## Global Constraints

- C++20, CMake ≥3.20 + Ninja, clang (llvm-mingw), `-Wall -Wextra -Werror`.
- Слои только «вниз»: `assets` ← `audio` ← `platform`/`tools`. SDL **только** `platform`/`tools`; `audio`/`assets` SDL-free.
- Новых внешних зависимостей нет; OGG через уже вендоренный `third_party/stb/stb_vorbis.c`.
- Аудио-поток (SDL callback) **без аллокаций/блокировок**: stream-голоса читают готовые кадры из SPSC-кольца; декод/ресемпл — на worker-потоке. `AudioStream`/`StreamSource` не уничтожаются на аудио-потоке (retired-очередь → `Mixer::collect()` на main).
- `Mixer` — общий пул ≤32 голосов; выход stereo S16 на частоте устройства.
- Громкости: `gv_sound_music_vol=35`, `gv_sound_effect_vol=100`, `gv_sound_fading=300` (defaults, линейно /100, clamp 0..1).
- Коммиты — на `main`, per-task, **только** пока пользователь это разрешил (да, разрешено в сессии).
- Документы UTF-8 без BOM; `nul=0`.
- Полный `ctest` (~30–40 мин) запускает контроллер, не исполнители (кроме Task 8, см. примечание).

---

### Task 1: Parity research (docs only)

**Files:**
- Create: `docs/research/p8b-music-ambient.md`

**Interfaces:**
- Produces: research-факты, на которые опираются Tasks 2–4 (порядок расширений, loop/fade, эмбиент-механизм, day/night).

- [ ] **Step 1: Собрать факты из оригинала** (инструменты из `AGENTS.md`; `Client.dll` ImageBase `0x12000000`, SHA-256 сверить `llvm-objdump -p`).

Обязательные пункты (указать файл, SHA-256, VA/RVA, инструмент, наблюдение):

1. `Client.dll` `FUN_120bef2c` (RVA `0xbef2c`): срезает завершающее 4-символьное расширение, затем перебирает список расширений из `.data` `PTR_DAT_120f9040` и берёт первый существующий файл (vtable `DAT_12110f38+4`). Снять **точный порядок и набор** строк из массива `PTR_DAT_120f9040` (objdump `-s -j .data` + расшифровать указатели; записать Порядок, напр. `.wav`, `.ogg`).
2. `Client.dll` стрим-менеджер: `FUN_120bfba4`→`FUN_120bfc00`→`FUN_120c0e78` (type 1/2 = `DARE_StreamCreateFile`), `DARE_StreamPlay_16` call-site (RVA и аргументы; подтвердить loop-аргумент). Указать, что музыка — stream, не sample.
3. Громкости/фейд: `Client.dll`/`Server.dll` чтение `gv_sound_music_vol` (default `0x23`), `gv_sound_effect_vol` (100), `gv_sound_speak_vol` (100), `gv_sound_fading` (300); как применяются к DARE (`MusicSetVolume`/`ChannelSetAttributes`), единицы.
4. Эмбиент день/ночь: определить, как `BLK_SENV` strings (music/day/night) попадают в клиент (host `GoldenLand.exe`/сообщение) и каким механизмом играются (stream/sample); политика переключения день↔ночь (порог фактора `Client.dll`/clock `+0xc`).
5. `BLK_SENV` header 16 B (в `l1_1` `{-1,-1,-1,-1}`) — подтвердить, что непрозрачен/неиспользуем для музыки.
6. `GoldenLand`/`.ini`: ключи `gv_sound_*` (если есть в shipped `.ini`) — записать.

Если факт не извлекается — зафиксировать это как «unverified» и какой проверяемый дефолт берём (см. spec §5/§9), с записью в `DECISIONS` при расхождении с provisional.

- [ ] **Step 2: Проверка документа**

```powershell
git diff --check
$b=[System.IO.File]::ReadAllBytes((Resolve-Path docs/research/p8b-music-ambient.md)); "bom={0:X2} nul={1}" -f $b[0],(($b|?{$_ -eq 0}).Count)
```

Expected: файл создан, нет NUL, нет BOM (`23`).

- [ ] **Step 3: Commit**

```powershell
git add docs/research/p8b-music-ambient.md
git commit -m "docs: research P8b music/ambient parity"
```

---

### Task 2: `LvlEnvironment` из `BLK_SENV`

**Files:**
- Modify: `src/assets/include/gl/assets/lvl.hpp`
- Modify: `src/assets/src/lvl.cpp`
- Modify: `src/game/include/gl/game/level.hpp`
- Modify: `src/game/src/level_loader.cpp`
- Test: `tests/assets/test_lvl.cpp` (add cases)
- Test: `tests/assets/test_real_levels.cpp` (add real case) — или `tests/assets/test_audio_real.cpp` (уже есть) для env.

**Interfaces:**
- Produces: `gl::assets::LvlEnvSound`, `gl::assets::LvlEnvironment`; `LvlData::environment`; `gl::game::Level::environment`.
- `LvlEnvSound { std::string path; float x,y,z,radius,vol_a,vol_b,field6,field7; uint32 a,b,c,d; }`
- `LvlEnvironment { std::string music, day_ambient, night_ambient; std::vector<LvlEnvSound> sounds; }`

- [ ] **Step 1: Падающий тест (synthetic LVL SENV)**

В `tests/assets/test_lvl.cpp` добавить тест, который строит `LvlData` через реальный LVL с `BLK_SENV` (использовать существующие helpers `tests/assets/test_lvl.cpp`; если нет — собрать минимальный LVL: 12 блоков). Проще: добавить кейс, читающий **реальный** `l1_1.lvl` из `GL_GAME_DIR` в `tests/assets/test_audio_real.cpp`:

```cpp
TEST_CASE("audio real: level environment from BLK_SENV" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto data = vfs->read("levels/lvl/l1_1.lvl");
    REQUIRE(data.has_value());
    auto lvl = parse_lvl(data.value());
    REQUIRE(lvl.has_value());
    CHECK(lvl->environment.music == "music\\GL06.wav");
    CHECK(lvl->environment.day_ambient == "sounds\\ambience\\grass, field\\dayloop.wav");
    CHECK(lvl->environment.night_ambient == "sounds\\ambience\\grass, field\\nightloop.wav");
    CHECK(lvl->environment.sounds.size() == 4);
    REQUIRE(!lvl->environment.sounds.empty());
    CHECK(lvl->environment.sounds[0].path == "sounds\\locations\\mech.wav");
    CHECK(lvl->environment.sounds[1].path == "sounds\\locations\\bulk.wav");
}
```

- [ ] **Step 2: Runs → падает (нет `environment`)**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"; $env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build 2>&1 | Select-Object -Last 15
```

Expected: compile error `LvlData` has no member `environment`.

- [ ] **Step 3: Реализовать**

`lvl.hpp`: добавить структуры (как в spec §4) и поле `LvlEnvironment environment;` в `LvlData`.

`lvl.cpp`: заменить `validate_environment` на `parse_environment(payload) -> Result<LvlEnvironment>`:
- прочитать 16 байт (skip), `u32 count`, 3 строки (`read_lvl_string`), затем `count` раз: `path = read_lvl_string`, затем 48 байт: 8 float (`read_f32le`/через ByteReader) и 4 `u32`. Использовать существующий `ByteReader`; имена полей:
  - `x,y,z,radius,vol_a,vol_b,field6,field7` (8 float) + `a,b,c,d` (4 u32).
- строгая проверка trailing bytes (как было).
- в `parse_lvl`, в обработке `BLK_SENV`, сохранять результат в `data.environment` (вместо `validate_environment`).
- Хедер 16 B не интерпретировать (skip).

`level.hpp`: добавить `gl::assets::LvlEnvironment environment;` в `Level`.
`level_loader.cpp`: после `level.triggers = lvl->triggers;` добавить `level.environment = lvl->environment;`.

- [ ] **Step 4: Прогнать**

```powershell
cmake --build build
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_assets_tests.exe --test-case="*lvl*"
build\bin\gl_assets_real_tests.exe --test-case="*audio real*,*level*"
```

Expected: PASS (env совпадает с l1_1).

- [ ] **Step 5: Commit**

```powershell
git add src/assets/include/gl/assets/lvl.hpp src/assets/src/lvl.cpp src/game/include/gl/game/level.hpp src/game/src/level_loader.cpp tests/assets/test_audio_real.cpp
git commit -m "feat: expose BLK_SENV environment from LVL"
```

---

### Task 3: резолвер путей аудио

**Files:**
- Create: `src/audio/include/gl/audio/audio_path.hpp`
- Create: `src/audio/src/audio_path.cpp`
- Modify: `src/audio/CMakeLists.txt`
- Test: `tests/audio/test_audio_path.cpp`
- Modify: `tests/audio/CMakeLists.txt`

**Interfaces:**
- Produces:
```cpp
using FileLoader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;
struct ResolvedAudio { std::string path; bool ogg = false; };
std::optional<ResolvedAudio> resolve_audio_path(const FileLoader& loader, std::string_view name);
```
- Порядок расширений: `.wav`, затем `.ogg` (verified research Task 1: массив
  `PTR_DAT_120f9040` = `.wav`, `.ogg`, sentinel).

- [ ] **Step 1: Падающий тест**

`tests/audio/test_audio_path.cpp`:

```cpp
#include <doctest/doctest.h>
#include "gl/audio/audio_path.hpp"
#include <map>
#include <string>

using namespace gl::audio;
using gl::assets::Bytes;

namespace {
Bytes tiny() { return Bytes{1, 2, 3}; }
} // namespace

TEST_CASE("resolve_audio_path probes .wav before .ogg") {
    std::vector<std::string> tried;
    FileLoader loader = [&](std::string_view p) -> gl::Result<Bytes> {
        tried.emplace_back(p);
        if (p == "music/gl06.ogg") return tiny();
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    auto r = resolve_audio_path(loader, "music\\GL06.wav");
    REQUIRE(r.has_value());
    CHECK(r->path == "music/gl06.ogg");
    REQUIRE(!tried.empty());
    CHECK(tried.front() == "music/gl06.wav");
    REQUIRE(tried.size() >= 2);
    CHECK(tried[1] == "music/gl06.ogg");
}

TEST_CASE("resolve_audio_path keeps an existing explicit path") {
    FileLoader loader = [](std::string_view p) -> gl::Result<Bytes> {
        if (p == "sounds/ambience/x/dayloop.wav") return tiny();
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    auto r = resolve_audio_path(loader, "sounds\\ambience\\x\\dayloop.wav");
    REQUIRE(r.has_value());
    CHECK(r->path == "sounds/ambience/x/dayloop.wav");
    CHECK_FALSE(r->ogg);
}

TEST_CASE("resolve_audio_path misses loudly with nullopt") {
    FileLoader loader = [](std::string_view) -> gl::Result<Bytes> {
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    CHECK_FALSE(resolve_audio_path(loader, "music\\nope.wav").has_value());
}
```

- [ ] **Step 2: Добавить тест в CMake и убедиться, что падает**

`tests/audio/CMakeLists.txt`: добавить `test_audio_path.cpp` в `gl_audio_tests`. `src/audio/CMakeLists.txt`: добавить `src/audio_path.cpp`. Build → ошибка (нет `audio_path.hpp`).

- [ ] **Step 3: Реализовать**

`audio_path.hpp` — как выше (include `gl/assets/bytes.hpp`, `result.hpp`, `cp1251.hpp`, `<functional>`, `<optional>`, `<string>`, `<string_view>`).

`audio_path.cpp`:
```cpp
#include "gl/audio/audio_path.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/log.hpp"

namespace gl::audio {
namespace {
bool ends_with(const std::string& s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}
} // namespace

std::optional<ResolvedAudio> resolve_audio_path(const FileLoader& loader, std::string_view name) {
    std::string base = gl::assets::normalize_virtual_path(name);
    if (loader) {
        if (ends_with(base, ".ogg")) {
            if (loader(base)) return ResolvedAudio{base, true};
        } else if (ends_with(base, ".wav")) {
            if (loader(base)) return ResolvedAudio{base, false};
        }
    }
    if (base.size() > 4 && base[base.size() - 4] == '.') base.resize(base.size() - 4);
    for (const char* ext : {".wav", ".ogg"}) {
        const std::string candidate = base + ext;
        if (loader && loader(candidate)) return ResolvedAudio{candidate, ext[1] == 'o'};
    }
    gl::log(gl::LogLevel::warning, "audio: cannot resolve sound path: " + std::string(name));
    return std::nullopt;
}
}
```

(Примечание: `loader` возвращает `Result<Bytes>`; `if (loader(x))` использует `operator bool` — валидно.)

- [ ] **Step 4: Прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*resolve_audio_path*"
```

Expected: PASS (3 cases).

- [ ] **Step 5: Commit**

```powershell
git add src/audio/include/gl/audio/audio_path.hpp src/audio/src/audio_path.cpp src/audio/CMakeLists.txt tests/audio/test_audio_path.cpp tests/audio/CMakeLists.txt
git commit -m "feat: add audio path resolver for music/ambience"
```

---

### Task 4: `StreamSource` + потоковый `AudioStream` (WAV)

**Files:**
- Create: `src/audio/include/gl/audio/stream_source.hpp`
- Create: `src/audio/include/gl/audio/audio_stream.hpp`
- Create: `src/audio/src/audio_stream.cpp`
- Modify: `src/audio/CMakeLists.txt`
- Test: `tests/audio/test_audio_stream.cpp`
- Modify: `tests/audio/CMakeLists.txt`

**Interfaces:**
- Produces:
```cpp
namespace gl::audio {
class StreamSource {
  public:
    virtual ~StreamSource() = default;
    // Копирует до `frames` стерео S16 при out_rate; возвращает записанные кадры (0 при underrun/EOF).
    virtual int pull(std::int16_t* out, int frames) = 0;
    virtual bool finished() const = 0;
    virtual void request_stop() = 0;
};
enum class StreamFormat { wav, ogg };
std::shared_ptr<StreamSource> open_stream(
    std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat format,
    bool loop, int out_rate);
}
```
- Worker-поток, SPSC-кольцо (готовые стерео-кадры при `out_rate`), ресемпл на worker, луп через seek. `open_stream` для `wav` — Task 4; для `ogg` — Task 5.

- [ ] **Step 1: Падающий тест (WAV, луп)**

`tests/audio/test_audio_stream.cpp`:

```cpp
#include <doctest/doctest.h>
#include "gl/audio/audio_stream.hpp"
#include "gl/assets/bytes.hpp"
#include <cstdint>
#include <memory>
#include <vector>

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
void put_tag(Bytes& b, const char* t) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(t[i])); }
std::shared_ptr<const Bytes> mono_wav(std::vector<std::int16_t> pcm, std::uint32_t rate) {
    Bytes b; put_tag(b, "RIFF"); put_u32(b, static_cast<std::uint32_t>(36 + pcm.size() * 2)); put_tag(b, "WAVE");
    put_tag(b, "fmt "); put_u32(b, 16); put_u16(b, 1); put_u16(b, 1); put_u32(b, rate);
    put_u32(b, rate * 2); put_u16(b, 2); put_u16(b, 16);
    put_tag(b, "data"); put_u32(b, static_cast<std::uint32_t>(pcm.size() * 2));
    for (auto s : pcm) put_u16(b, static_cast<std::uint16_t>(s));
    return std::make_shared<const Bytes>(std::move(b));
}
} // namespace

TEST_CASE("audio stream pulls WAV frames at source rate") {
    auto wav = mono_wav({1000, 2000, 3000, 4000}, 44100);
    auto stream = open_stream(wav, StreamFormat::wav, false, 44100);
    REQUIRE(stream != nullptr);
    std::vector<std::int16_t> out(4 * 2, 0);
    int got = 0;
    for (int i = 0; i < 200 && got < 4; ++i) got += stream->pull(out.data(), 4 - got);
    CHECK(got == 4);
    CHECK(out[0] == 1000);   // L
    CHECK(out[1] == 1000);   // R (mono dup)
    CHECK(out[6] == 4000);
    CHECK(stream->finished());
}

TEST_CASE("audio stream loops WAV") {
    auto wav = mono_wav({111, 222, 333}, 8000);
    auto stream = open_stream(wav, StreamFormat::wav, true, 8000);
    REQUIRE(stream != nullptr);
    std::vector<std::int16_t> out(6 * 2, 0);
    int got = 0;
    for (int i = 0; i < 400 && got < 6; ++i) got += stream->pull(out.data() + got * 2, 6 - got);
    CHECK(got == 6);
    CHECK(out[0] == 111);
    CHECK(out[2] == 222);
    CHECK(out[4] == 333);
    CHECK(out[6] == 111); // луп со start
}
```

- [ ] **Step 2: CMake + падает**

Добавить `src/audio_stream.cpp` в `src/audio/CMakeLists.txt`, `test_audio_stream.cpp` в `tests/audio/CMakeLists.txt`. Build → нет `audio_stream.hpp`.

- [ ] **Step 3: Реализовать `stream_source.hpp`**

```cpp
#pragma once
#include <cstdint>
namespace gl::audio {
class StreamSource {
  public:
    virtual ~StreamSource() = default;
    virtual int pull(std::int16_t* out, int frames) = 0;
    virtual bool finished() const = 0;
    virtual void request_stop() = 0;
};
} // namespace gl::audio
```

- [ ] **Step 4: Реализовать `audio_stream.hpp`**

```cpp
#pragma once
#include "gl/assets/bytes.hpp"
#include "gl/audio/stream_source.hpp"
#include <memory>
namespace gl::audio {
enum class StreamFormat { wav, ogg };
std::shared_ptr<StreamSource> open_stream(
    std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat format,
    bool loop, int out_rate);
} // namespace gl::audio
```

- [ ] **Step 5: Реализовать `audio_stream.cpp` (WAV; OGG — Task 5)**

Полная реализация. Ключевые элементы:

```cpp
#include "gl/audio/audio_stream.hpp"
#include "gl/assets/log.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

namespace gl::audio {
namespace {
constexpr std::size_t kRingFrames = 1u << 15; // 32768 стерео-кадров

std::uint16_t rd_u16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t rd_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
bool tag_eq(const std::uint8_t* p, const char* t) { return std::memcmp(p, t, 4) == 0; }

class WavStream final : public StreamSource {
  public:
    WavStream(std::shared_ptr<const gl::assets::Bytes> bytes, bool loop, int out_rate)
        : bytes_(std::move(bytes)), loop_(loop), out_rate_(out_rate > 0 ? out_rate : 44100) {
        if (!parse_header()) { finished_.store(true); return; }
        ring_.assign(kRingFrames * 2, 0);
        worker_ = std::thread([this] { run(); });
    }
    ~WavStream() override {
        stop_.store(true, std::memory_order_release);
        if (worker_.joinable()) worker_.join();
    }
    int pull(std::int16_t* out, int frames) override {
        if (frames <= 0) return 0;
        const auto w = write_frames_.load(std::memory_order_acquire);
        const auto r = read_frames_.load(std::memory_order_relaxed);
        const std::uint64_t avail = w - r;
        const int n = static_cast<int>(std::min<std::uint64_t>(static_cast<std::uint64_t>(frames), avail));
        for (int i = 0; i < n; ++i) {
            const std::size_t idx = static_cast<std::size_t>((r + i) % kRingFrames) * 2;
            out[i * 2] = ring_[idx];
            out[i * 2 + 1] = ring_[idx + 1];
        }
        std::memset(out + n * 2, 0, sizeof(std::int16_t) * static_cast<std::size_t>(frames - n) * 2);
        read_frames_.store(r + static_cast<std::uint64_t>(n), std::memory_order_release);
        return n;
    }
    bool finished() const override { return finished_.load(std::memory_order_acquire); }
    void request_stop() override { stop_.store(true, std::memory_order_release); }

  private:
    bool parse_header() {
        const auto& d = *bytes_;
        if (d.size() < 12 || !tag_eq(d.data(), "RIFF") || !tag_eq(d.data() + 8, "WAVE")) return false;
        std::uint16_t format = 0, channels = 0, bits = 0; std::uint32_t rate = 0;
        bool have_fmt = false; std::size_t off = 12, data_off = 0, data_len = 0;
        while (off + 8 <= d.size()) {
            const std::uint8_t* c = d.data() + off; std::uint32_t csize = rd_u32(c + 4); std::size_t body = off + 8;
            if (body + csize > d.size()) csize = static_cast<std::uint32_t>(d.size() - body);
            if (tag_eq(c, "fmt ")) {
                if (csize < 16) return false;
                format = rd_u16(d.data() + body); channels = rd_u16(d.data() + body + 2);
                rate = rd_u32(d.data() + body + 4); bits = rd_u16(d.data() + body + 14);
                if (format == 0xFFFE && csize >= 26) format = rd_u16(d.data() + body + 24);
                have_fmt = true;
            } else if (tag_eq(c, "data")) { data_off = body; data_len = csize; }
            off = body + csize + (csize & 1u);
        }
        if (!have_fmt || data_off == 0 || (format != 1) || (channels != 1 && channels != 2) ||
            (bits != 8 && bits != 16) || rate == 0) return false;
        src_rate_ = rate; src_channels_ = channels; src_bits_ = bits; data_off_ = data_off; data_len_ = data_len;
        return true;
    }
    // Ресемпл stereo к out_rate_ по абсолютным позициям источника.
    // Чанк чанк декодируется последовательно; prev-кадр (base-1) переносится,
    // чтобы интерполировать на границах чанков без разрыва.
    void run() {
        const double step = static_cast<double>(src_rate_) / static_cast<double>(out_rate_);
        constexpr std::size_t kChunkSrc = 4096;
        std::vector<float> stereo;
        std::vector<float> combined;
        std::vector<std::int16_t> outbuf;
        std::uint64_t base = 0;        // абсолютный source-кадр начала текущего чанка
        double next_pos = 0.0;         // абсолютная source-позиция для вывода
        float prev_l = 0.0f, prev_r = 0.0f;
        bool have_prev = false;
        for (;;) {
            if (stop_.load(std::memory_order_acquire)) break;
            const std::size_t frames = decode_chunk(stereo, kChunkSrc);
            if (frames == 0) {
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
            if (prefix) { combined[0] = prev_l; combined[1] = prev_r; }
            for (std::size_t i = 0; i < frames; ++i) {
                combined[(i + prefix) * 2] = stereo[i * 2];
                combined[(i + prefix) * 2 + 1] = stereo[i * 2 + 1];
            }
            const std::uint64_t first_abs = base - prefix; // абсолютный индекс combined[0]
            outbuf.clear();
            for (;;) {
                double p = next_pos < static_cast<double>(first_abs)
                               ? static_cast<double>(first_abs)
                               : next_pos;
                const std::size_t i = static_cast<std::size_t>(p - static_cast<double>(first_abs));
                if (i + 1 >= total) break; // нужен следующий кадр — ждём чанк
                const float frac = static_cast<float>(p - std::floor(p));
                const float l = combined[i * 2] + (combined[(i + 1) * 2] - combined[i * 2]) * frac;
                const float r = combined[i * 2 + 1] +
                                (combined[(i + 1) * 2 + 1] - combined[i * 2 + 1]) * frac;
                outbuf.push_back(static_cast<std::int16_t>(
                    std::clamp(l, -32768.0f, 32767.0f)));
                outbuf.push_back(static_cast<std::int16_t>(
                    std::clamp(r, -32768.0f, 32767.0f)));
                next_pos += step;
            }
            prev_l = stereo[(frames - 1) * 2];
            prev_r = stereo[(frames - 1) * 2 + 1];
            have_prev = true;
            base += frames;
            push_frames(outbuf);
        }
    }
    // Декодирует до max_frames stereo-кадров в `stereo` (float), возвращает число.
    std::size_t decode_chunk(std::vector<float>& stereo, std::size_t max_frames) {
        const auto& d = *bytes_;
        if (read_src_ >= data_len_) return 0;
        const std::size_t bytes_per_sample = src_bits_ / 8;
        const std::size_t frame_bytes = bytes_per_sample * src_channels_;
        std::size_t max_by_bytes = (data_len_ - read_src_) / frame_bytes;
        std::size_t frames = std::min(max_frames, max_by_bytes);
        stereo.assign(frames * 2, 0.0f);
        for (std::size_t f = 0; f < frames; ++f) {
            float l, r;
            if (src_bits_ == 16) {
                l = static_cast<std::int16_t>(rd_u16(d.data() + data_off_ + read_src_ + f * frame_bytes));
                r = src_channels_ == 1 ? l : static_cast<std::int16_t>(rd_u16(d.data() + data_off_ + read_src_ + f * frame_bytes + 2));
            } else {
                l = (static_cast<int>(d[data_off_ + read_src_ + f * frame_bytes]) - 128) * 256.0f;
                r = src_channels_ == 1 ? l : (static_cast<int>(d[data_off_ + read_src_ + f * frame_bytes + 1]) - 128) * 256.0f;
            }
            stereo[f * 2] = l; stereo[f * 2 + 1] = r;
        }
        read_src_ += frames * frame_bytes;
        return frames;
    }
    void seek_start() { read_src_ = 0; }
    void push_frames(const std::vector<std::int16_t>& frames) {
        std::size_t count = frames.size() / 2;
        std::size_t done = 0;
        while (done < count) {
            if (stop_.load(std::memory_order_acquire)) return;
            const auto w = write_frames_.load(std::memory_order_relaxed);
            const auto r = read_frames_.load(std::memory_order_acquire);
            const std::size_t space = static_cast<std::size_t>(kRingFrames - (w - r));
            if (space == 0) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); continue; }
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

    std::shared_ptr<const gl::assets::Bytes> bytes_;
    bool loop_ = false;
    int out_rate_ = 44100;
    std::uint32_t src_rate_ = 44100;
    std::uint16_t src_channels_ = 1, src_bits_ = 16;
    std::size_t data_off_ = 0, data_len_ = 0, read_src_ = 0;
    float carry_l_ = 0, carry_r_ = 0;
    std::vector<std::int16_t> ring_;
    std::atomic<std::uint64_t> read_frames_{0}, write_frames_{0};
    std::atomic<bool> finished_{false}, stop_{false};
    std::thread worker_;
};
} // namespace

std::shared_ptr<StreamSource> open_stream(
    std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat format, bool loop, int out_rate) {
    if (!bytes) return nullptr;
    switch (format) {
        case StreamFormat::wav: {
            auto wav = std::make_shared<WavStream>(std::move(bytes), loop, out_rate);
            if (wav->finished()) return nullptr; // parse failure
            return wav;
        }
        case StreamFormat::ogg: return nullptr; // Task 5
    }
    return nullptr;
}
} // namespace gl::audio
```

Примечание к реализации: `WavStream::finished()` при parse-failure — `finished_` уже true, но worker не запущен; `open_stream` проверяет это до создания thread (конструктор ставит finished при parse fail). Убедиться, что деструктор не join-ит не запущенный thread (`joinable()` false).

- [ ] **Step 6: Прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*audio stream*"
```

Expected: PASS (2 cases). Если луп/границы дают клик — это ок для P8b, но значения на стыке должны совпасть (тест).

- [ ] **Step 7: Commit**

```powershell
git add src/audio/include/gl/audio/stream_source.hpp src/audio/include/gl/audio/audio_stream.hpp src/audio/src/audio_stream.cpp src/audio/CMakeLists.txt tests/audio/test_audio_stream.cpp tests/audio/CMakeLists.txt
git commit -m "feat: add streaming WAV source with ring and loop"
```

---

### Task 5: OGG в `AudioStream`

**Files:**
- Modify: `src/audio/src/audio_stream.cpp`
- Modify: `tests/audio/CMakeLists.txt` (+ real test binary)
- Create: `tests/audio/test_real_main.cpp`
- Create: `tests/audio/test_audio_stream_real.cpp`

**Interfaces:**
- Consumes: `open_stream(..., StreamFormat::ogg, ...)`.
- Produces: OGG branch в `open_stream` (stb_vorbis streaming в worker).

- [ ] **Step 1: Real-test binary**

`tests/audio/test_real_main.cpp` (как `tests/assets/test_real_main.cpp`):

```cpp
#define DOCTEST_CONFIG_IMPLEMENT
#include <cstdlib>
#include <doctest/doctest.h>
int main(int argc, char** argv) {
    doctest::Context context(argc, argv);
    const int result = context.run();
    if (std::getenv("GL_GAME_DIR") == nullptr) return 77;
    return result;
}
```

`tests/audio/CMakeLists.txt` добавить:
```cmake
add_executable(gl_audio_real_tests
    test_real_main.cpp
    test_audio_stream_real.cpp
)
target_include_directories(gl_audio_real_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_audio_real_tests PRIVATE gl_audio gl_assets)
gl_enable_warnings(gl_audio_real_tests)
add_test(NAME gl_audio_real_tests COMMAND gl_audio_real_tests)
set_tests_properties(gl_audio_real_tests PROPERTIES SKIP_RETURN_CODE 77)
```

`tests/audio/test_audio_stream_real.cpp`:

```cpp
#include "gl/audio/audio_stream.hpp"
#include "gl/assets/vfs.hpp"
#include <cstdlib>
#include <doctest/doctest.h>
#include <memory>
#include <vector>

using namespace gl::audio;

namespace { bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; } }

TEST_CASE("audio stream real: OGG music streams nonzero frames" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto bytes = vfs->read("music/gl06.ogg");
    REQUIRE(bytes.has_value());
    auto data = std::make_shared<const gl::assets::Bytes>(std::move(bytes.value()));
    auto stream = open_stream(data, StreamFormat::ogg, true, 44100);
    REQUIRE(stream != nullptr);
    std::vector<std::int16_t> out(1024 * 2, 0);
    int got = 0;
    for (int i = 0; i < 200 && got == 0; ++i) got = stream->pull(out.data(), 1024);
    CHECK(got > 0);
    stream->request_stop();
}
```

- [ ] **Step 2: Падает (ogg → nullptr)**

Build → real test fails (`open_stream` returns nullptr for ogg).

- [ ] **Step 3: Реализовать OGG-worker**

В `audio_stream.cpp` добавить `class OggStream final : public StreamSource` (аналогично WavStream: ring/pull/push/stop) с декодом через stb_vorbis streaming:

- Инкапсулировать stb_vorbis в `assets` (он уже владеет stb_vorbis из P8a).
  Создать `third_party/stb/stb_vorbis_decl.h` с публичными `extern "C"`
  объявлениями официального API `stb_vorbis.c`: `struct stb_vorbis;`,
  структура `stb_vorbis_info` (`unsigned int sample_rate; int channels;
  unsigned int setup_memory_required; unsigned int setup_temp_memory_required;
  unsigned int temp_memory_required; int max_frame_size;`) и функции
  `stb_vorbis_open_memory`, `stb_vorbis_close`, `stb_vorbis_get_info`,
  `stb_vorbis_get_frame_short_interleaved`, `stb_vorbis_seek_start`.
  Подключать этот заголовок в `src/assets/src/decode_ogg.cpp` (заменив
  ручной прототип из P8a) и в новом `src/assets/src/ogg_stream.cpp`.

**Далее:** расширить `src/assets` потоковым API, инкапсулирующим stb. Добавить `src/assets/include/gl/assets/ogg_stream.hpp`:
```cpp
#pragma once
#include "gl/assets/bytes.hpp"
#include <cstdint>
#include <memory>
#include <span>
namespace gl::assets {
class OggDecoder {
  public:
    static std::unique_ptr<OggDecoder> open(std::shared_ptr<const Bytes> bytes);
    ~OggDecoder();
    int sample_rate() const;
    int channels() const;
    // Декодирует до `samples_per_channel` кадров в interleaved int16; возвращает кадры.
    int read(std::int16_t* out, int samples_per_channel);
    void seek_start();
  private:
    struct Impl; std::unique_ptr<Impl> impl_;
};
}
```
`src/assets/src/ogg_stream.cpp` реализует через `stb_vorbis_open_memory`/`get_info`/`get_frame_short_interleaved`/`seek_start`/`close` (включить `extern "C"` прототипы + локальную копию `stb_vorbis_info`? Actually `stb_vorbis_get_info` returns struct by value; need full struct definition. Including `<stb_vorbis.c>` in this TU (like stb_impl) gives definitions and compiles implementation again → duplicate symbols with gl_assets' stb_vorbis.c!). 

Избежать дублирования: перенести **declarations** stb_vorbis в `stb_vorbis.c` недоступны. Вариант: компилировать stb_vorbis в отдельную библиотеку `stb_vorbis` (add_library) и включать `stb_vorbis.c` header? stb_vorbis.c contains both decl+impl; you can `#define STB_VORBIS_HEADER_ONLY`? No such macro.

**Проверенный путь:** stb_vorbis предоставляет публичные функции; прототипы можно объявить самому, а `stb_vorbis_info` — определить вручную (layout стабилен, public API):
```c
typedef struct { unsigned int sample_rate; int channels; unsigned int setup_memory_required;
  unsigned int setup_temp_memory_required; unsigned int temp_memory_required; int max_frame_size; } stb_vorbis_info;
```
и прототипы: `open_memory`, `close`, `get_info`, `get_frame_short_interleaved`, `seek_start`. Это public API (документировано в stb_vorbis.h); руками объявлять — приемлемо, но хрупко. **Предпочтительно:** вендорить `stb_vorbis.h`? В stb репозитории есть только `stb_vorbis.c`. 

Решение для плана: добавить в `third_party/stb/` файл `stb_vorbis_decl.h` с ручными `extern "C"` прототипами + структурами из публичного API, включить его в `decode_ogg.cpp` (вместо ручного прототипа) и в `ogg_stream.cpp`. Research Task 1 фиксирует используемые функции. (Это чинит и P8a мелкий долг «hand-written prototype».)

Затем `OggDecoder` использует `stb_vorbis_get_frame_short_interleaved(v, channels, buf, n)`.

- `OggStream` в `audio_stream.cpp` использует `gl::assets::OggDecoder` (audio→assets уже разрешено) + resample-код, общий с WAV (вынести общий resampler в helper `resample_stereo(...)` внутри cpp, использовать в обоих).
- `open_stream(StreamFormat::ogg)` создаёт `OggStream`.

Так как resample/ring/pull идентичны WAV, план допускает вынести базовый класс `StreamBase` (ring/pull/push/resample) и наследников `WavStream`/`OggStream`, реализующих `decode_chunk`. Сделать так (DRY).

- [ ] **Step 4: Прогнать**

```powershell
cmake --build build
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_audio_tests.exe --test-case="*audio stream*"
build\bin\gl_audio_real_tests.exe --test-case="*OGG*"
```

Expected: PASS (unit + real OGG).

- [ ] **Step 5: Commit**

```powershell
git add third_party/stb/stb_vorbis_decl.h src/assets/include/gl/assets/ogg_stream.hpp src/assets/src/ogg_stream.cpp src/assets/src/decode_ogg.cpp CMakeLists.txt src/audio/src/audio_stream.cpp tests/audio/CMakeLists.txt tests/audio/test_real_main.cpp tests/audio/test_audio_stream_real.cpp
git commit -m "feat: add OGG streaming source via stb_vorbis"
```

---

### Task 6: расширение `Mixer` (stream/loop/fade/handles/retire)

**Files:**
- Modify: `src/audio/include/gl/audio/mixer.hpp`
- Modify: `src/audio/src/mixer.cpp`
- Test: `tests/audio/test_mixer.cpp` (add cases)

**Interfaces:**
- Consumes: `StreamSource` (Task 4/5), `AudioClip`.
- Produces (P8a API сохраняется; `play` теперь возвращает handle):
```cpp
using VoiceHandle = std::uint32_t;
VoiceHandle play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain = 1.0f, bool loop = false);
VoiceHandle play_stream(std::shared_ptr<StreamSource> stream, float gain = 1.0f);
void stop(VoiceHandle handle);
void set_gain(VoiceHandle handle, float gain, std::uint32_t fade_ms = 0);
void collect();
int output_rate() const;
int output_channels() const;
```

- [ ] **Step 1: Тесты (fade/loop/handle/stream/retire)**

`tests/audio/test_mixer.cpp` добавить:
- `loops a sample voice`: clip {100,200}, loop; mix 4 frames → 100,200,100,200.
- `fade to zero deactivates`: play gain=1; `set_gain(h,0,10)` (10мс); mix enough frames; output decays and voice removed (subsequent output 0).
- `stop silences a voice`: play; `stop(h)`; mix → 0.
- `stream voice pulls frames`: fake `StreamSource` returning constant 1000 stereo; `play_stream`; mix 2 frames → 1000.
- `retired stream is not destroyed on audio thread`: fake stream records `request_stop`/destruction thread id; after `stop`+mix, call `collect()`; assert destructor ran on main thread (store `std::thread::id` in fake dtor, compare to main).

(Fake stream class in test implementing `StreamSource`.)

- [ ] **Step 2: Реализовать header**

Добавить в `mixer.hpp`:
```cpp
#include "gl/audio/stream_source.hpp"
...
using VoiceHandle = std::uint32_t;
...
private:
enum class CommandKind { start_clip, start_stream, stop, set_gain };
struct Command {
    CommandKind kind = CommandKind::start_clip;
    VoiceHandle handle = 0;
    std::shared_ptr<const gl::assets::AudioClip> clip;
    std::shared_ptr<StreamSource> stream;
    float gain = 1.0f;
    std::uint32_t fade_ms = 0;
    bool loop = false;
};
struct Voice {
    VoiceHandle handle = 0;
    std::shared_ptr<const gl::assets::AudioClip> clip;
    std::shared_ptr<StreamSource> stream;
    double pos = 0.0;
    float gain = 1.0f, target = 1.0f, fade_step = 0.0f;
    bool loop = false, active = false;
    std::uint64_t order = 0;
};
static constexpr int kMaxChunk = 1024;
static constexpr int kRetiredCapacity = 256;
void apply_command(const Command& c);
void start_voice_clip(const Command& c);
void start_voice_stream(const Command& c);
Voice* find_voice(VoiceHandle h);
void retire_stream(std::shared_ptr<StreamSource> s);
VoiceHandle next_handle_ = 1;
std::array<std::uint32_t, kMaxChunk * 2> scratch_{};
std::array<std::int32_t, kMaxChunk * 2> accum_{};
// retired SPSC (audio -> main)
std::array<std::shared_ptr<StreamSource>, kRetiredCapacity> retired_{};
std::atomic<int> retired_head_{0}, retired_tail_{0};
```

- [ ] **Step 3: Реализовать `mixer.cpp`**

Ключевые части:
- `play(clip,gain,loop)`: push `start_clip` с handle=`next_handle_++`; return handle.
- `play_stream(stream,gain)`: аналогично `start_stream`.
- `stop(h)`, `set_gain(h,gain,fade)` — push команды.
- `set_output` — как есть + helper getters.
- `apply_command`: start_clip/start_stream → найти свободный/вытеснить, заполнить Voice; stop → деактивировать, retire stream; set_gain → найти голос, `target=gain`, `fade_step = (target-gain)/max(1, fade_ms*out_rate/1000)` если fade>0 иначе `gain=target`.
- `retire_stream`: producer (audio) кладёт в `retired_` ring (если place есть); иначе — **нельзя free на аудио** → если полон, оставить в голосе (`active=false`, но keep shared_ptr?) — упростим: ring capacity 256, при переполнении `std::terminate`? Лучше: если полон, оставить shared_ptr в «parked» статическом vector? Никак без alloc. Принять: ring 256 достаточно (не более 32 голосов, retired очищается каждый `collect`). Если всё же полон — оставить `stream` в голосе (не терять) и повторно пытаться в следующем retire; т.е. voice не освобождается до успешного retire. Реализуется флагом `pending_retire`.
   
   Проще: `retire_stream` возвращает bool (успех). При stop/deactivate: если retire успешен — `stream.reset()`; иначе оставить `stream` в голосе (голос inactive, stream живёт до `collect` освободит место и следующий mix попробует снова). Добавить в mix после drain: повторная попытка retire для inactive-voices с stream.
- `collect()`: main thread, читает retired ring (`tail`..`head`) и `reset()` shared_ptr (освобождает → деструктор на main).
- `mix`: chunks `kMaxChunk`; для каждого chunk:
  - `accum_.fill(0)` (только используемая длина).
  - sample voices: per frame interpolate (loop wrap `while(pos>=count) pos-=count`), gain fade per sample.
  - stream voices: `int got = stream->pull(scratch_.data(), chunk_frames)` (stereo); add `scratch[..]*gain*master`; if finished and got==0 → deactivate+retire.
  - per frame clamp accum → out.
  - fade update per sample: `gain += fade_step; if target reached clamp`.
- Keep master applied.

Аудио-поток без аллокаций/блокировок: `accum_`/`scratch_`/`retired_` —
члены фиксированного размера; `mix` не вызывает `new`/`malloc`/mutex.
`play`/`stop`/`set_gain` (main-поток) пишут команды в SPSC-очередь; stream
retirement — в SPSC `retired_`, `collect()` (main) освобождает.

- [ ] **Step 4: Прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*mixer*"
```

Expected: PASS (старые + новые кейсы).

- [ ] **Step 5: Commit**

```powershell
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp tests/audio/test_mixer.cpp
git commit -m "feat: add stream voices, loop, fade, and retirement to mixer"
```

---

### Task 7: `Soundscape` контроллер

**Files:**
- Create: `src/audio/include/gl/audio/soundscape.hpp`
- Create: `src/audio/src/soundscape.cpp`
- Modify: `src/audio/CMakeLists.txt`
- Test: `tests/audio/test_soundscape.cpp`
- Modify: `tests/audio/CMakeLists.txt`

**Interfaces:**
- Consumes: `Mixer` (Task 6), `resolve_audio_path` (Task 3), `StreamSource`/`open_stream` (Task 4/5), `LvlEnvironment` (Task 2).
- Produces:
```cpp
using FileLoader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;
using StreamFactory = std::function<std::shared_ptr<StreamSource>(
    std::shared_ptr<const gl::assets::Bytes>, StreamFormat, bool, int)>;
class Soundscape {
  public:
    Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory = {});
    void set_music_volume(float v);
    void set_ambient_volume(float v);
    void apply(const gl::assets::LvlEnvironment& env, bool day);
    void set_day_night(bool day);
    void update();
    void stop();
    bool music_playing() const;   // для тестов/логов
};
```

- [ ] **Step 1: Тест (fake factory/loader)**

`tests/audio/test_soundscape.cpp`: fake `StreamSource` (constant frames), fake `FileLoader` возвращает `Bytes{1}` для любых `music/...`/`ambient...`; `StreamFactory` запоминает, какие байты/формат/loop/rate ему передали и возвращает fake.

Кейсы:
- `apply` открывает music stream (loop=true) и day-ambient (loop=true) при `day=true`; `music_playing()`.
- `set_day_night(false)` → появляется night ambient, а day-ambient получает `set_gain(0)`: проверить на фейке через Mixer? Проще: Soundscape ведёт список активных handle; проверить, что запрошен новый stream с night-путём (factory log). И/или `Mixer` introspection.
- `stop` закрывает (вызывает `request_stop` на fake) и `music_playing()==false`.
- громкости: `set_music_volume(0.5)` → `Mixer::set_gain` для music handle (наблюдать через fake/mixer?).

(Если интроспекция Mixer недоступна — тестировать через fake factory/loader + счётчики; добавить в fake `pulled`/`stop_called`.)

- [ ] **Step 2: Реализовать header/cpp**

`apply`: 
```cpp
void Soundscape::apply(const LvlEnvironment& env, bool day) {
    stop();
    music_name_ = env.music; day_name_ = env.day_ambient; night_name_ = env.night_ambient;
    day_ = day; has_env_ = true;
    start_music();
    start_ambient(day ? day_name_ : night_name_);
    music_playing_ = true;
}
```
`start_music`: resolve (loader, name, expect ogg), `open_stream(bytes, ogg, true, mixer_.output_rate())` через factory; `music_handle_ = mixer_.play_stream(stream, music_vol_)`.
`start_ambient(kind)`: resolve, format (ogg/wav по resolved.ogg), `open_stream(...,true,rate)`; `ambient_handle_ = mixer_.play_stream(stream, 0.0f)` затем `mixer_.set_gain(handle, ambient_vol_, fade_ms_)` где fade_ms из `set_fade_ms`.
`set_day_night(bool day)`: если !has_env_/same → return; если старый ambient active → `mixer_.set_gain(ambient_handle_,0,fade_ms_)`; открыть новый ambient с gain 0 → `set_gain(new, ambient_vol_, fade_ms_)`; заменить handle.
`set_music_volume`: `music_vol_=clamp; if music_handle_ mixer_.set_gain(music_handle_, music_vol_, 0)`.
`set_ambient_volume`: аналогично.
`update`: `mixer_.collect()`.
`stop`: `if music_handle_ mixer_.stop; ...; mixer_.collect(); music_playing_=false; has_env_=false`.
`set_fade_ms(uint32)` (default 300) — добавить метод (нужен для glgame из `gv_sound_fading`).

- [ ] **Step 3: Прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*soundscape*"
```

Expected: PASS.

- [ ] **Step 4: Commit**

```powershell
git add src/audio/include/gl/audio/soundscape.hpp src/audio/src/soundscape.cpp src/audio/CMakeLists.txt tests/audio/test_soundscape.cpp tests/audio/CMakeLists.txt
git commit -m "feat: add Soundscape controller for music and day/night ambience"
```

---

### Task 8: интеграция в `glgame` + docs

**Files:**
- Modify: `tools/glgame/main.cpp`
- Modify: `tools/glgame/CMakeLists.txt` (если нужно — уже линкует `gl_audio`)
- Create: `docs/research/p8b-music-ambient.md` (если Task 1 не закрыл — обновить)
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`

**Interfaces:**
- Consumes: `Soundscape`, `Config::get_int`, `Level::environment`, `day_night_factor`.

- [ ] **Step 1: Members + config**

В `class Game` добавить (порядок: после `sound_bank_`, до `audio_device_`):
```cpp
std::unique_ptr<gl::audio::Soundscape> soundscape_;
```
В `init_audio()` после успешного открытия device и `audio_device_.emplace(...)`:
```cpp
const int music_vol = config_.get_int("gv_sound_music_vol").value_or(35);
const int effect_vol = config_.get_int("gv_sound_effect_vol").value_or(100);
const int fade_ms = config_.get_int("gv_sound_fading").value_or(300);
soundscape_ = std::make_unique<gl::audio::Soundscape>(
    *mixer_,
    [this](std::string_view p) -> gl::Result<gl::assets::Bytes> { return vfs_.read(p); });
soundscape_->set_music_volume(std::clamp(music_vol,0,100)/100.0f);
soundscape_->set_ambient_volume(std::clamp(effect_vol,0,100)/100.0f);
soundscape_->set_fade_ms(static_cast<std::uint32_t>(std::max(0,fade_ms)));
apply_level_audio();
```
Добавить метод:
```cpp
void apply_level_audio() {
    if (!soundscape_ || !level_) return;
    const bool day = gl::game::day_night_factor(calendar_.now()) >= 0.5;
    soundscape_->apply(level_->level().environment, day);
}
```

- [ ] **Step 2: Level load/unload wiring**

В `load_level()`, в начале (после закрытия overlay): `if (soundscape_) soundscape_->stop();`. В конце успешной загрузки (после `level_.emplace`/`triggers_.reset`): `apply_level_audio();`.
(Во время `boot()` level грузится до `init_audio()`, поэтому `apply_level_audio()` вызывается в конце `init_audio()`.)

- [ ] **Step 3: Per-frame day/night + update**

В `run_interactive()` после `calendar_.advance(now)`:
```cpp
if (soundscape_) {
    soundscape_->set_day_night(gl::game::day_night_factor(calendar_.now()) >= 0.5);
    soundscape_->update();
}
```
(и в `screenshot()`/`run_interactive` завершении — `soundscape_->stop()` перед выходом, если создан.)

- [ ] **Step 4: Don't create Soundscape in screenshot/`--no-audio`**

`init_audio()` уже возвращает рано при `options_.no_audio || screenshot_mode_`; `soundscape_` тогда null → `apply_level_audio`/loop проверяют null. ОК.

- [ ] **Step 5: Сборка + focused проверки**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe
build\bin\gl_audio_real_tests.exe
build\bin\gl_assets_real_tests.exe --test-case="*audio real*,*level*"
build\bin\glgame.exe --help
```

Expected: сборка ок; все focused PASS; `--help` не менялся (флаги P8a).

- [ ] **Step 6: Docs**

`docs/research/p8b-music-ambient.md` — обновить/дополнить фактами Task 1 (если ещё нет).
`docs/STATUS.md` — секция P8b вверху: задача, spec/plan/research, D-120, реализовано, focused-проверка (фактический вывод), статус `in progress` / manual gate open (пользователь), Open Questions.
`docs/PROJECT.md` — P8 row: P8b implemented, P8c/P8d remain.

- [ ] **Step 7: Полный ctest — НЕ в исполнителе**

Не запускать полный `ctest` здесь (30–40 мин). Контроллер запустит после задачи.

- [ ] **Step 8: Commit**

```powershell
git add tools/glgame/main.cpp docs/research/p8b-music-ambient.md docs/STATUS.md docs/PROJECT.md
git commit -m "feat: wire level music and day/night ambience in glgame"
```

---

## Self-Review (проверено автором плана)

- **Spec coverage:** §4 → Task 2; §5 → Task 3; §6 → Tasks 4/5; §7 → Task 6; §8/§9 → Tasks 7/8; §10 → Task 8; §11 → Tasks 4–7 (ошибки/деградация); §12 тесты распределены; §15 → Task 1.
- **Placeholders:** нет TBD/TODO; код приведён для ключевых частей. Task 5 добавляет `stb_vorbis_decl.h` (чинит P8a-долг «hand-written prototype»).
- **Type consistency:** `StreamSource`/`open_stream`/`StreamFormat`, `Mixer::{VoiceHandle,play,play_stream,stop,set_gain,collect,output_rate}`, `Soundscape::{apply,set_day_night,set_volume,set_fade_ms,update,stop}`, `LvlEnvironment` согласованы между задачами и spec.
- **Порядок задач:** 1 research → 2 env → 3 resolver → 4 WAV stream → 5 OGG → 6 mixer → 7 soundscape → 8 glgame; зависимости только назад.
- **Риск:** сетевой код потока/ring — покрыт unit-тестами (pull/loop/stop/retire) и real OGG; ресемпл на worker; аудио-поток без аллокаций.
