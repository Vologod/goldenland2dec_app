# P8c-followup Ambient Scheduling Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Make `BLK_SENV` positional ambience match `Client.dll`: loop vs random-interval one-shots (`a,b`), volume from `vol_b` scaled by `gv_sound_effect_vol`.

**Architecture:** `audio::Ambience` becomes an SDL-free scheduler driven by `update(..., now_ms)`, mirroring `FUN_120bc5a4`/`FUN_120bd02c`. `Mixer` gains a thread-safe `is_active()` query so one-shots are rescheduled only after playback ends. `glgame` supplies `SDL_GetTicks64()` and `effect_vol/100`.

**Tech Stack:** C++20, CMake+Ninja, doctest, SDL2 (tools only), existing `gl_audio`/`gl_assets`.

**Spec:** `docs/specs/2026-12-10-p8c-followup-ambient-scheduling-design.md`

## Global Constraints

- C++20; build with CMake ≥3.20 + Ninja; SDL2 only in `platform`/`app`/`render`/`ui`/`tools`.
- `audio`/`assets` stay SDL-free; no new third-party dependencies.
- Do not commit game assets. Docs UTF-8 without BOM, no NUL bytes, no literal `\n` artifacts.
- No code comments unless truly necessary; `PascalCase` types, `snake_case` functions/variables/files.
- TDD: write the failing test, run it, implement, run it green.
- Full `ctest` requires `GL_GAME_DIR`; real tests skip (exit 77) without it.
- Never claim success without command output. Manual audible gates are the user's.
- Commit only when the user explicitly asks; otherwise leave changes staged/none.

---

### Task 1: Research — client scheduler/volume evidence

**Files:**
- Create: `docs/research/p8c-followup-ambient-scheduling.md`
- Modify: `docs/research/p8c-positional-audio.md:402` (§11 note that `vol_b` is now the volume source)

**Interfaces:**
- Consumes: `Client.dll` at `I:\Games\Златогорье-2\Client.dll`.
- Produces: RVA/offset evidence used by Tasks 2–3 and D-122.

- [x] **Step 1: Re-run the disassembler evidence in the repo toolchain**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd02c --stop-address=0x120bd0a2 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd262 --stop-address=0x120bd2c0 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bcf00 --stop-address=0x120bcfc0 "I:\Games\Златогорье-2\Client.dll"
```

- [x] **Step 2: Write the research document**

```markdown
# P8c-followup — ambient scheduling + `vol_b`: research

Дата: 2026-12-10. Задача: Task 1 плана P8c-followup.
Спека: `docs/specs/2026-12-10-p8c-followup-ambient-scheduling-design.md`.

## 0. Файлы / ревизия

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |

Инструмент: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`,
декомпилят `.local/decomp/client/decompiled.c`.

## 1. Громкость

- `FUN_120bd02c` play path: `0x120bd2bd fld dword ptr [rec+0x20]` — громкость
  берётся из `+0x20`.
- `cfg = [DAT_12106b08+0x8c]`; `0x120bd2b7 je 0x120bd642` — при `cfg==0`
  выход без запуска.
- `FUN_120bcd1c`: `0x120bcf08 fld [rec+0x20]`,
  `0x120bcfb0 fild [cfg+0x8c]; 0x120bcfb6 fmul [rec+0x20]`.
- `vol_a` (`+0x1c`) — не громкость: `0x120bd4a3 push [rec+0x1c];
  0x120bd4af call 0x120bf7c4` (`DARE_ChannelSetEAXMix`).
- Live mapping P8c: `+0x1c = vol_a (field4)`, `+0x20 = vol_b (field5)`.

## 2. Планировщик

- `0x120bd069 call 0x120bf800` (`DARE_ChannelIsActive` wrapper),
  `0x120bd06e cmp eax,1; 0x120bd071 je return` — активный канал не
  перезапускается.
- `0x120bd095 cmp [rec+4],[this+0x78]; 0x120bd09c jae 0x120bd262`:
  `rec[+4] < prevFrame` → перепланировать (`next = now + interval`),
  иначе (окно `prevFrame <= rec[+4] <= now`) — запуск.
- Интервалы (decompiled `FUN_120bd02c`, строки 123462–123475):
  `base = rec[+0x2c]`; флаг `0x8` и `base < rec[+0x30]` →
  `next = now + base*100 + ROUND((b-a)*100 * rand01)`, иначе
  `next = now + base*100`; `rand01 = _rand()/32768`.
- Флаги: `0x1` night-only, `0x2` day-only (сравнение с `1.0`/`0.0`),
  `0x8` random interval, `0x80` loop.
- Группы `+0x38` (один участник/проход, отсечка 60 s) — в `l1_1` `d=0`,
  не моделируются.

## 3. `l1_1` записи

| # | path | vol_b | field6 | field7 | a | b | c |
|---|---|---|---|---|---|---|---|
| 0 | mech.wav | 1.0 | 4.1 | 63.8 | 25 | 40 | 0x80 |
| 1 | bulk.wav | 0.70 | 3.9 | 60.5 | 14 | 43 | 0x8 |
| 2 | bulk.wav | 0.76 | 3.7 | 52.9 | 14 | 31 | 0x8 |
| 3 | bulk.wav | 0.70 | 3.4 | 50.4 | 12 | 31 | 0x8 |

`mech` — loop; `bulk` — one-shot, пауза `a*100 … b*100` мс после клипа.

## 4. Остаток (вне среза)

- Кривая затухания/пана DARE (`dare.dll`) — следующий подпроект;
  «mech громче» не лечится `vol_b` (у mech `vol_b=1.0`).
- Начальное значение `rec[+0x04]` live не снято; модель «просрочен →
  планировать» соответствует ветке кода.
- Группы `+0x38`, `0x4`, `0x40`, `0x100`, continuous day/night
  crossfade интервала — не моделируются.

## 5. Команды

```powershell
$od=".local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd02c --stop-address=0x120bd0a2 "I:\Games\Златогорье-2\Client.dll"
```
```

- [x] **Step 3: Add the correction note to P8c research §11**

Append to `docs/research/p8c-positional-audio.md` after §11 item 5:

```markdown
6. **Громкость:** уточнено в P8c-followup (дизассемблер `0x120bd2bd`,
   `0x120bcf08`): клиент читает громкость из `+0x20` (`vol_b`), а `+0x1c`
   (`vol_a`) передаёт в `DARE_ChannelSetEAXMix`. Модель P8c «volume=vol_a»
   заменена; см. `docs/research/p8c-followup-ambient-scheduling.md`.
```

- [x] **Step 4: Verify docs encoding**

```powershell
Get-ChildItem docs\research\p8c-followup-ambient-scheduling.md |
  ForEach-Object {
    $b=[System.IO.File]::ReadAllBytes($_.FullName)
    "nul=" + (($b | Where-Object {$_ -eq 0}).Count)
    "bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
  }
```

Expected: `nul=0`, `bom=False`.

- [x] **Step 5: Commit (only if the user asked)**

```bash
git add docs/research/p8c-followup-ambient-scheduling.md docs/research/p8c-positional-audio.md
git commit -m "docs: extract P8c-followup scheduler and volume evidence"
```

---

### Task 2: `Mixer::is_active`

**Files:**
- Modify: `src/audio/include/gl/audio/mixer.hpp:22-25` (public API), `:54-72` (`Voice::active`)
- Modify: `src/audio/src/mixer.cpp:190-195` (add method)
- Test: `tests/audio/test_mixer.cpp` (append)

**Interfaces:**
- Consumes: `Mixer::VoiceHandle` (`std::uint32_t`).
- Produces: `bool Mixer::is_active(VoiceHandle) const`; used by Task 3 `Ambience`.

- [x] **Step 1: Write the failing test**

Append to `tests/audio/test_mixer.cpp`:

```cpp
TEST_CASE("mixer reports whether a voice is active") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    CHECK_FALSE(mixer.is_active(0));

    auto handle = mixer.play(make_clip(44100, 1, {1000}), 1.0f);
    CHECK_FALSE(mixer.is_active(handle));

    run(mixer, 1);
    CHECK(mixer.is_active(handle));

    mixer.stop(handle);
    run(mixer, 1);
    CHECK_FALSE(mixer.is_active(handle));
}
```

- [x] **Step 2: Run test to verify it fails**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="mixer reports whether a voice is active"
```

Expected: compile error `no member named 'is_active'`.

- [x] **Step 3: Add the API and atomic flag**

In `src/audio/include/gl/audio/mixer.hpp`, after `void set_mute(...)` add:

```cpp
    bool is_active(VoiceHandle handle) const;
```

Replace `bool active = false;` inside `struct Voice` with:

```cpp
        std::atomic<bool> active{false};
```

- [x] **Step 4: Implement the query**

In `src/audio/src/mixer.cpp`, after `Mixer::set_listener`:

```cpp
bool Mixer::is_active(VoiceHandle handle) const {
    if (handle == 0) return false;
    for (const Voice& voice : voices_)
        if (voice.active.load(std::memory_order_acquire) && voice.handle == handle) return true;
    return false;
}
```

Existing `voice.active` reads/writes keep compiling via `atomic<bool>` conversion;
no other edits are required.

- [x] **Step 5: Run tests to verify they pass**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*mixer*"
```

Expected: all mixer cases pass, 0 failed.

- [x] **Step 6: Commit (only if the user asked)**

```bash
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp tests/audio/test_mixer.cpp
git commit -m "feat: expose thread-safe Mixer::is_active"
```

---

### Task 3: `Ambience` scheduler, `vol_b`, effect volume, day/night gate

**Files:**
- Modify: `src/audio/include/gl/audio/ambience.hpp` (full rewrite)
- Modify: `src/audio/src/ambience.cpp` (full rewrite)
- Test: `tests/audio/test_ambience.cpp` (full rewrite)

**Interfaces:**
- Consumes: `Mixer::play_positional_stream`, `Mixer::set_listener`, `Mixer::set_mute`, `Mixer::stop`, `Mixer::collect`, `Mixer::is_active`; `LvlEnvSound`; `resolve_audio_path`; `open_stream`.
- Produces: `Ambience::{set_effect_volume,apply,update(x,y,day,now_ms),stop}`; used by Task 5.

> **Post-review fix (2026-12-10):** a queued start that never materializes is
> guarded by `seen_active` + `pending_deadline_ms` (`grace = max(a*100, 250 ms)`)
> and rescheduled. The code blocks below are synced to the shipped scheduler so
> a copy cannot reintroduce the wedge.

- [x] **Step 1: Write the failing tests (full file)**

Replace `tests/audio/test_ambience.cpp` with:

```cpp
#include <doctest/doctest.h>
#include "gl/audio/ambience.hpp"
#include "gl/assets/bytes.hpp"
#include "gl/assets/lvl.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace gl::audio;
using gl::assets::Bytes;
using gl::assets::LvlEnvSound;

namespace {
class FakeStream : public StreamSource {
  public:
    explicit FakeStream(int frames = -1) : remaining_(frames) {}

    int pull(std::int16_t* out, int frames) override {
        if (remaining_ == 0) return 0;
        int count = frames;
        if (remaining_ > 0) count = std::min(frames, remaining_);
        for (int f = 0; f < count; ++f) {
            out[f * 2] = 1000;
            out[f * 2 + 1] = 1000;
        }
        if (remaining_ > 0) remaining_ -= count;
        pulled += count;
        return count;
    }
    bool finished() const override { return remaining_ == 0; }
    void request_stop() override { stop_called = true; }

    int pulled = 0;
    bool stop_called = false;

  private:
    int remaining_ = -1;
};

struct OpenRecord {
    std::string path;
    StreamFormat format = StreamFormat::wav;
    bool loop = false;
    int rate = 0;
    std::shared_ptr<FakeStream> stream;
};

FileLoader make_loader() {
    return [](std::string_view p) -> gl::Result<Bytes> {
        if (p == "sounds/locations/mech.wav" || p == "sounds/locations/bulk.wav")
            return Bytes(p.begin(), p.end());
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
}

StreamFactory make_factory(std::vector<OpenRecord>& log, int frames = -1) {
    return [&log, frames](std::shared_ptr<const Bytes> bytes, StreamFormat format, bool loop,
                          int rate) -> std::shared_ptr<StreamSource> {
        if (!bytes) return nullptr;
        auto stream = std::make_shared<FakeStream>(frames);
        log.push_back(
            OpenRecord{std::string(bytes->begin(), bytes->end()), format, loop, rate, stream});
        return stream;
    };
}

LvlEnvSound make_sound(std::string path, float x, float y, float field6, float vol_b,
                       float field7, std::uint32_t flags, std::uint32_t a = 10,
                       std::uint32_t b = 10) {
    LvlEnvSound sound;
    sound.path = std::move(path);
    sound.x = x;
    sound.y = y;
    sound.field6 = field6;
    sound.vol_b = vol_b;
    sound.field7 = field7;
    sound.c = flags;
    sound.a = a;
    sound.b = b;
    return sound;
}

std::vector<std::int16_t> run(Mixer& mixer, int frames) {
    std::vector<std::int16_t> out(static_cast<std::size_t>(frames) * 2, 0);
    mixer.mix(out.data(), frames);
    return out;
}

bool any_audible(const std::vector<std::int16_t>& out) {
    for (std::int16_t sample : out)
        if (sample != 0) return true;
    return false;
}

float magnitude(const std::vector<std::int16_t>& out, std::size_t frame = 0) {
    const float left = static_cast<float>(out[frame * 2]);
    const float right = static_cast<float>(out[frame * 2 + 1]);
    return std::sqrt(left * left + right * right);
}

RandomFn fixed_random(float value) {
    return [value]() { return value; };
}
} // namespace

TEST_CASE("ambience schedules only resolvable records and opens lazily") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));

    std::vector<LvlEnvSound> sounds;
    sounds.push_back(make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80));
    sounds.push_back(make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 0, 0x8, 10, 20));
    sounds.push_back(make_sound("", 0, 0, 5, 1.0f, 100, 0x80));
    sounds.push_back(make_sound("sounds/locations/missing.wav", 0, 0, 5, 1.0f, 100, 0x80));

    ambience.apply(sounds);
    CHECK(log.empty());

    ambience.update(0.0f, 0.0f, true, 1000);
    CHECK(log.empty());

    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/mech.wav");
    CHECK(log[0].loop);
    CHECK(log[0].rate == mixer.output_rate());
}

TEST_CASE("ambience uses the random interval span when flag 0x8 is set") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.5f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 0.7f, 100, 0x8, 10, 20)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2499);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 2500);
    REQUIRE(log.size() == 1);
    CHECK_FALSE(log[0].loop);
}

TEST_CASE("ambience reschedules a one-shot after the clip ends") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log, 2), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 0.7f, 100, 0x8, 14, 43)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2400);
    REQUIRE(log.size() == 1);

    run(mixer, 1);
    ambience.update(0.0f, 0.0f, true, 2401);
    CHECK(log.size() == 1);
    run(mixer, 1);
    run(mixer, 1);

    ambience.update(0.0f, 0.0f, true, 2402);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 3801);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 3802);
    CHECK(log.size() == 2);
}

TEST_CASE("ambience keeps a loop emitter running without restarting") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);
    CHECK(log[0].loop);
    run(mixer, 1);

    ambience.update(0.0f, 0.0f, true, 2001);
    ambience.update(0.0f, 0.0f, true, 10000);
    CHECK(log.size() == 1);
}

TEST_CASE("ambience uses vol_b as the effective gain") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 0.5f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(magnitude(out) == doctest::Approx(500.0f).epsilon(0.01));
}

TEST_CASE("ambience treats zero vol_b as full volume") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 0.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(magnitude(out) == doctest::Approx(1000.0f).epsilon(0.01));
}

TEST_CASE("ambience ignores vol_a") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    LvlEnvSound sound = make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80);
    sound.vol_a = 0.1f;
    ambience.apply({sound});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(magnitude(out) == doctest::Approx(1000.0f).epsilon(0.01));
}

TEST_CASE("ambience scales positional gain by effect volume") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.set_effect_volume(0.5f);
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(magnitude(out) == doctest::Approx(500.0f).epsilon(0.01));
}

TEST_CASE("ambience does not open streams when effect volume is zero") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.set_effect_volume(0.0f);
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    CHECK(log.empty());
}

TEST_CASE("ambience uses field6 as the inner attenuation distance") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 75, 50, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(magnitude(out) == doctest::Approx(500.0f).epsilon(0.05));
}

TEST_CASE("ambience is silent outside the outer radius") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(500.0f, 500.0f, true, 1000);
    ambience.update(500.0f, 500.0f, true, 2000);
    auto out = run(mixer, 4);
    for (std::int16_t sample : out) CHECK(sample == 0);
}

TEST_CASE("ambience gate delays a night-only emitter until night") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 2001);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 3000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 3001);
    REQUIRE(log.size() == 1);
}

TEST_CASE("ambience mutes an active night-only loop in the day") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81)});

    ambience.update(0.0f, 0.0f, false, 1000);
    ambience.update(0.0f, 0.0f, false, 2000);
    REQUIRE(log.size() == 1);
    CHECK(any_audible(run(mixer, 1)));

    ambience.update(0.0f, 0.0f, true, 3000);
    auto out = run(mixer, 1);
    for (std::int16_t sample : out) CHECK(sample == 0);
}

TEST_CASE("ambience retries a failed stream open after the interval") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    int attempts = 0;
    StreamFactory factory = [&attempts](std::shared_ptr<const Bytes>, StreamFormat, bool,
                                        int) -> std::shared_ptr<StreamSource> {
        ++attempts;
        return nullptr;
    };
    Ambience ambience(mixer, make_loader(), factory, fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    CHECK(attempts == 1);
    ambience.update(0.0f, 0.0f, true, 2999);
    CHECK(attempts == 1);
    ambience.update(0.0f, 0.0f, true, 3000);
    CHECK(attempts == 2);
}

TEST_CASE("ambience stop requests stop on active streams") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);
    run(mixer, 1);
    ambience.stop();
    run(mixer, 1);
    mixer.collect();
    CHECK(log[0].stream->stop_called);
}

TEST_CASE("ambience holds a pending zero-interval loop start for the grace floor") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 0)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1000);
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.size() == 1);
    run(mixer, 1);
    CHECK(log.size() == 1);
    CHECK_FALSE(log[0].stream->stop_called);

    ambience.update(0.0f, 0.0f, true, 1002);
    CHECK(log.size() == 1);
}

TEST_CASE("ambience reschedules an emitter whose start never becomes active") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log, 2), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 0.7f, 100, 0x8, 10, 20)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);

    run(mixer, 2048);

    ambience.update(0.0f, 0.0f, true, 2001);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 3000);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 4000);
    REQUIRE(log.size() == 2);
    CHECK(any_audible(run(mixer, 1)));
}
```

- [x] **Step 2: Run tests to verify they fail**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*ambience*"
```

Expected: failures because `update` lacks `now_ms`, and volume/scheduling are old.

- [x] **Step 3: Rewrite the header**

Replace `src/audio/include/gl/audio/ambience.hpp` with:

```cpp
#pragma once
#include "gl/assets/bytes.hpp"
#include "gl/assets/lvl.hpp"
#include "gl/audio/audio_path.hpp"
#include "gl/audio/audio_stream.hpp"
#include "gl/audio/mixer.hpp"
#include "gl/audio/stream_source.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace gl::audio {

using StreamFactory = std::function<std::shared_ptr<StreamSource>(
    std::shared_ptr<const gl::assets::Bytes>, StreamFormat, bool, int)>;
using RandomFn = std::function<float()>;

class Ambience {
  public:
    Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory = {}, RandomFn random = {});
    ~Ambience();

    void set_effect_volume(float v);
    void apply(const std::vector<gl::assets::LvlEnvSound>& sounds);
    void update(float listener_x, float listener_y, bool day, std::uint64_t now_ms);
    void stop();

  private:
    struct Emitter {
        Mixer::VoiceHandle handle = 0;
        std::shared_ptr<const gl::assets::Bytes> bytes;
        StreamFormat format = StreamFormat::wav;
        float x = 0.0f, y = 0.0f, inner = 0.0f, outer = 0.0f, gain = 1.0f;
        std::uint32_t flags = 0;
        std::uint32_t interval_min_ms = 0;
        std::uint32_t interval_span_ms = 0;
        std::uint64_t next_ms = 0;
        std::uint64_t pending_deadline_ms = 0;
        bool loop = false;
        bool muted = false;
        bool seen_active = false;
    };

    std::uint64_t interval_ms(const Emitter& emitter);
    void schedule(Emitter& emitter, std::uint64_t now_ms);
    void update_mute(Emitter& emitter, bool day);

    Mixer& mixer_;
    FileLoader loader_;
    StreamFactory factory_;
    RandomFn random_;
    float effect_volume_ = 1.0f;
    std::vector<Emitter> emitters_;
    std::uint64_t prev_ms_ = 0;
    bool have_prev_ = false;
};

} // namespace gl::audio
```

- [x] **Step 4: Rewrite the implementation**

Replace `src/audio/src/ambience.cpp` with:

```cpp
#include "gl/audio/ambience.hpp"
#include "gl/assets/log.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>
#include <string>
#include <utility>

namespace gl::audio {
namespace {
constexpr std::uint64_t kPendingGraceFloorMs = 250;

float default_random01() {
    static thread_local std::mt19937 rng{static_cast<std::uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count())};
    static thread_local std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    return dist(rng);
}

std::uint32_t deciseconds_to_ms(std::uint32_t value) {
    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();
    if (value > kMax / 100u) return kMax;
    return value * 100u;
}

bool gate_blocks(std::uint32_t flags, bool day) {
    if ((flags & 0x1u) != 0 && day) return true;
    if ((flags & 0x2u) != 0 && !day) return true;
    return false;
}
} // namespace

Ambience::Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory, RandomFn random)
    : mixer_(mixer), loader_(std::move(loader)),
      factory_(factory ? std::move(factory) : StreamFactory(open_stream)),
      random_(random ? std::move(random) : RandomFn(default_random01)) {}

Ambience::~Ambience() { stop(); }

void Ambience::set_effect_volume(float v) { effect_volume_ = std::clamp(v, 0.0f, 1.0f); }

void Ambience::apply(const std::vector<gl::assets::LvlEnvSound>& sounds) {
    stop();
    for (const auto& sound : sounds) {
        if (sound.path.empty() || sound.field7 <= 0.0f) continue;
        auto resolved = resolve_audio_path(loader_, sound.path);
        if (!resolved) continue;
        auto bytes = loader_(resolved->path);
        if (!bytes) {
            gl::log(gl::LogLevel::warning, "ambience: cannot load audio: " + resolved->path);
            continue;
        }
        Emitter emitter;
        emitter.bytes = std::make_shared<const gl::assets::Bytes>(std::move(bytes.value()));
        emitter.format = resolved->ogg ? StreamFormat::ogg : StreamFormat::wav;
        emitter.x = sound.x;
        emitter.y = sound.y;
        emitter.outer = sound.field7;
        emitter.inner =
            (sound.field6 > 0.0f && sound.field6 < sound.field7) ? sound.field6 : 0.0f;
        emitter.gain = (sound.vol_b > 0.0f) ? std::clamp(sound.vol_b, 0.0f, 1.0f) : 1.0f;
        emitter.flags = sound.c;
        emitter.loop = (sound.c & 0x80u) != 0;
        emitter.interval_min_ms = deciseconds_to_ms(sound.a);
        if ((sound.c & 0x8u) != 0 && sound.a < sound.b)
            emitter.interval_span_ms = deciseconds_to_ms(sound.b - sound.a);
        emitters_.push_back(std::move(emitter));
    }
}

std::uint64_t Ambience::interval_ms(const Emitter& emitter) {
    std::uint64_t interval = emitter.interval_min_ms;
    if (emitter.interval_span_ms != 0) {
        const float r = std::clamp(random_(), 0.0f, 1.0f);
        interval += static_cast<std::uint64_t>(std::llround(
            static_cast<double>(emitter.interval_span_ms) * static_cast<double>(r)));
    }
    return interval;
}

void Ambience::schedule(Emitter& emitter, std::uint64_t now_ms) {
    const std::uint64_t interval = interval_ms(emitter);
    const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
    emitter.next_ms = (now_ms > maximum - interval) ? maximum : now_ms + interval;
}

void Ambience::update_mute(Emitter& emitter, bool day) {
    const bool night_only = (emitter.flags & 0x1u) != 0;
    const bool day_only = (emitter.flags & 0x2u) != 0;
    bool muted = false;
    if (day_only) {
        muted = !day;
    } else if (night_only) {
        muted = day;
    }
    if (muted != emitter.muted) {
        mixer_.set_mute(emitter.handle, muted);
        emitter.muted = muted;
    }
}

void Ambience::update(float listener_x, float listener_y, bool day, std::uint64_t now_ms) {
    mixer_.set_listener(listener_x, listener_y);
    if (!have_prev_) {
        have_prev_ = true;
        prev_ms_ = now_ms;
        for (Emitter& emitter : emitters_) schedule(emitter, now_ms);
        mixer_.collect();
        return;
    }
    for (Emitter& emitter : emitters_) {
        if (emitter.handle != 0) {
            if (mixer_.is_active(emitter.handle)) {
                emitter.seen_active = true;
                update_mute(emitter, day);
                continue;
            }
            if (emitter.seen_active) {
                emitter.handle = 0;
            } else if (now_ms >= emitter.pending_deadline_ms) {
                mixer_.stop(emitter.handle);
                emitter.handle = 0;
                schedule(emitter, now_ms);
                continue;
            } else {
                continue;
            }
        }
        if (emitter.next_ms > now_ms) continue;
        if (emitter.next_ms < prev_ms_) {
            schedule(emitter, now_ms);
            continue;
        }
        if (gate_blocks(emitter.flags, day)) {
            emitter.next_ms = 1;
            continue;
        }
        if (effect_volume_ <= 0.0f) {
            schedule(emitter, now_ms);
            continue;
        }
        auto stream = factory_(emitter.bytes, emitter.format, emitter.loop, mixer_.output_rate());
        if (!stream) {
            gl::log(gl::LogLevel::warning, "ambience: cannot open stream");
            schedule(emitter, now_ms);
            continue;
        }
        emitter.handle = mixer_.play_positional_stream(
            std::move(stream), emitter.x, emitter.y, emitter.inner, emitter.outer,
            emitter.gain * effect_volume_);
        if (emitter.handle == 0) {
            schedule(emitter, now_ms);
            continue;
        }
        emitter.seen_active = false;
        emitter.muted = false;
        const std::uint64_t grace =
            std::max<std::uint64_t>(emitter.interval_min_ms, kPendingGraceFloorMs);
        const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
        emitter.pending_deadline_ms =
            (now_ms > maximum - grace) ? maximum : now_ms + grace;
        update_mute(emitter, day);
    }
    prev_ms_ = now_ms;
    mixer_.collect();
}

void Ambience::stop() {
    for (const Emitter& emitter : emitters_) mixer_.stop(emitter.handle);
    emitters_.clear();
    mixer_.collect();
    prev_ms_ = 0;
    have_prev_ = false;
}

} // namespace gl::audio
```

- [x] **Step 5: Build and run the ambience suite**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*ambience*"
```

Expected: all ambience cases pass, 0 failed.

- [x] **Step 6: Run the whole audio unit suite**

```powershell
build\bin\gl_audio_tests.exe
```

Expected: `0 failed` (sound bank/mixer/path/stream/soundscape/ambience).

- [x] **Step 7: Commit (only if the user asked)**

```bash
git add src/audio/include/gl/audio/ambience.hpp src/audio/src/ambience.cpp tests/audio/test_ambience.cpp
git commit -m "feat: schedule positional ambience with vol_b and effect volume"
```

---

### Task 4: Real `l1_1` field assertions

**Files:**
- Modify: `tests/assets/test_audio_real.cpp:44-61`

**Interfaces:**
- Consumes: `parse_lvl` `LvlEnvSound` fields (`vol_b,field6,field7,a,b,c`).
- Produces: real-data gate for Task 3 mapping.

- [x] **Step 1: Extend the real test**

After the existing path checks in `audio real: level environment from BLK_SENV`, add:

```cpp
    const auto& mech = lvl->environment.sounds[0];
    CHECK(mech.vol_b == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(mech.field6 == doctest::Approx(4.1f).epsilon(0.001));
    CHECK(mech.field7 == doctest::Approx(63.8f).epsilon(0.001));
    CHECK(mech.a == 25);
    CHECK(mech.b == 40);
    CHECK(mech.c == 0x80u);

    const auto& bulk = lvl->environment.sounds[1];
    CHECK(bulk.vol_b == doctest::Approx(0.70f).epsilon(0.001));
    CHECK(bulk.a == 14);
    CHECK(bulk.b == 43);
    CHECK(bulk.c == 0x08u);
```

- [x] **Step 2: Run the real test**

```powershell
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build --target gl_assets_real_tests
build\bin\gl_assets_real_tests.exe --test-case="*level environment*"
```

Expected: pass; skipped only if `GL_GAME_DIR` is missing.

- [x] **Step 3: Commit (only if the user asked)**

```bash
git add tests/assets/test_audio_real.cpp
git commit -m "test: assert l1_1 ambience scheduling fields"
```

---

### Task 5: `glgame` wiring (clock + effect volume)

**Files:**
- Modify: `tools/glgame/main.cpp:971-973` (ambience construction)
- Modify: `tools/glgame/main.cpp:1062-1063` (update call)

**Interfaces:**
- Consumes: `Ambience::set_effect_volume`, `Ambience::update(..., now_ms)`.
- Produces: end-to-end wiring used by full `ctest`.

- [x] **Step 1: Pass effect volume at construction**

After the `ambience_` construction block (line 973), add:

```cpp
        ambience_->set_effect_volume(std::clamp(effect_vol, 0, 100) / 100.0f);
```

- [x] **Step 2: Pass the frame clock**

Replace the update call with:

```cpp
                ambience_->update(center.x, center.y,
                                  gl::game::day_night_factor(calendar_.now()) >= 0.5, now);
```

- [x] **Step 3: Build and smoke-check**

```powershell
cmake --build build
build\bin\glgame.exe --help
```

Expected: build OK; help lists the P8a flags unchanged.

- [x] **Step 4: Commit (only if the user asked)**

```bash
git add tools/glgame/main.cpp
git commit -m "feat: drive ambience scheduler from game clock and effect volume"
```

---

### Task 6: Decision, docs, full verification

**Files:**
- Modify: `docs/DECISIONS.md` (append D-122)
- Modify: `docs/STATUS.md` (task result + next)
- Modify: `docs/PROJECT.md` (P8 row)
- Modify: `docs/plans/2026-12-10-p8c-followup-ambient-scheduling.md` (checkboxes)

**Interfaces:**
- Consumes: all previous tasks.
- Produces: recorded decision and evidence.

- [x] **Step 1: Append D-122 to `docs/DECISIONS.md`**

Add after the D-121 row:

```markdown
| D-122 | 2026-12-10 | P8c-followup positional ambience scheduling: `audio::Ambience` mirrors `FUN_120bc5a4`/`FUN_120bd02c` — loop (`c&0x80`) stays continuous, non-loop sources are one-shots rescheduled after playback ends; interval = `a*100` ms plus `round((b-a)*100*rand01)` when `c&0x8` and `a<b`; first launch after one interval (overdue `+0x04` path); active channels are never restarted (`DARE_ChannelIsActive==1` returns early); volume = `vol_b` (`+0x20`, `0 -> full`) scaled by `gv_sound_effect_vol/100` (`cfg==0` -> no positional start), `vol_a` (`+0x1c`) is EAX mix and is not modeled. `Mixer::is_active` exposes voice liveness (`Voice::active` is atomic). Non-goals: DARE attenuation/pan curve (`dare.dll`), groups `d`, random position offset, EAX, continuous day/night interval crossfade, Android lifecycle. | Client-side scheduler/volume are statically extractable and live-verified (`a,b,c,d -> +0x2c/+0x30/+0x34/+0x38`, `vol_b -> +0x20`); fixes the P8c user-oracle divergence (bulk looping continuously, wrong volume field). Mech loudness remains a DARE-curve concern. Spec `docs/specs/2026-12-10-p8c-followup-ambient-scheduling-design.md`. |
```

- [x] **Step 2: Run the full test suite with game data**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: `100% tests passed, 0 tests failed` (record the real test count and
`Total Test time`). Close `glgame.exe` first if linking fails.

- [x] **Step 3: Update `docs/STATUS.md`**

Replace the `Current task (2026-12-10)` block with a completed
`P8c-followup` section: what changed, `gl_audio_tests` / real test outputs,
full `ctest` count/time, manual audible gate open (user), and next step
(DARE curve research for mech loudness).

- [x] **Step 4: Update `docs/PROJECT.md` P8 row**

Append to the P8 row: `P8c-followup (планировщик a,b + vol_b + effect
volume) реализован 2026-12-10 (D-122)`, plus the test status and remaining
DARE curve.

- [x] **Step 5: Mark this plan complete**

Tick all checkboxes in this plan file.

- [x] **Step 6: Commit (only if the user asked)**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md docs/plans/2026-12-10-p8c-followup-ambient-scheduling.md
git commit -m "docs: record P8c-followup scheduling implementation"
```

---

## Self-Review

- Spec §1–2 (scheduler, vol_b, effect volume, is_active, glgame) → Tasks 2, 3, 5.
- Spec §3 research → Task 1.
- Spec §4 `l1_1` fields → Task 4.
- Spec §6–7 tests/acceptance/docs → Tasks 3, 4, 6.
- Spec §8 risks/out-of-scope → documented in Task 1 research and D-122.
- Types/signatures: `Ambience::update(..., now_ms)`, `set_effect_volume`,
  `Mixer::is_active` are identical across Tasks 2/3/5.
- No placeholders; commit steps are gated on explicit user request.
