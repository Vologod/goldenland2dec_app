# P8-B10b — ambient groups implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Моделировать group-планировщик SENV ambient (`+0x38`) в `audio::Ambience`, чтобы на `l12_1`/`l1_2` играл один участник группы, и закрыть P8-B10b.

**Architecture:** Research-гейт подтверждает group-цикл `FUN_120bc5a4` и group-ветку `FUN_120bd02c`; затем `Emitter::group` + group-проход в `Ambience::update` с общим `service_lifecycle`/`start_emitter`; unit-тесты на синтетических группах и real-тест на `l12_1`/`l1_2`.

**Tech Stack:** C++20, CMake+Ninja, doctest, SDL-free `audio` слой, `gl_assets` (`GameVfs`, `parse_lvl`), `llvm-objdump` (i686 PE).

## Global Constraints

- Оригинал — источник истины (`Client.dll`); факты в `docs/research/` с файлом/SHA-256/RVA/инструментом. «Похожие» реализации запрещены.
- Production-код меняется только в `src/audio/include/gl/audio/ambience.hpp`, `src/audio/src/ambience.cpp`, `tests/audio/*`, `tests/audio/CMakeLists.txt`.
- Non-group scheduler (`d==0`) не меняется; group=0 эмиттеры идут прежним путём.
- Слои только вниз; SDL в `audio` не добавлять.
- Без комментариев в коде без необходимости; стиль существующий.
- Docs UTF-8 без BOM (`nul=0`); markdown через `write`/`edit`.
- Focused-тесты после задач; полный `ctest` — один раз в closure. `GL_GAME_DIR` для real-тестов.
- Закрыть `glgame.exe` перед build. Не пушить без указания. Коммит после каждой задачи.
- Manual audible gate — пользователь; агент pass не подтверждает.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
```

---

### Task 1: Research gate — group scheduler model

**Files:**
- Modify: `docs/research/p8b10b-ambient-groups.md` (создать)
- Modify: `docs/research/p8c-positional-audio.md` (уточнить §7, если нужно)

**Interfaces:**
- Consumes: ничего.
- Produces: точная модель group-цикла/pick/cutoff и outcome A/B/C для Task 4.

- [ ] **Step 1: Дизасм group-цикла**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bc5a4 --stop-address=0x120bd02c "I:\Games\Златогорье-2\Client.dll" 2>$null
```

Подтвердить по инструкциям (не только decompiled `123096–123205`):
- сбор уникальных `+0x38` (включая `0`);
- условие `ChannelIsActive==1 || prev < next`;
- старт всех участников окна `prev < next <= now`;
- idle-ветку random pick (формула индекса, day/night гейт).

- [ ] **Step 2: Дизасм group-ветки `FUN_120bd02c`**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd02c --stop-address=0x120bd660 "I:\Games\Златогорье-2\Client.dll" 2>$null
```

Подтвердить/опровергнуть: `60000 ms` cutoff (условие,min gap, формула
`next = now + ROUND(base*100*rand)`), ветку `next < prev` без cutoff,
ветку `next >= prev` (старт).

- [ ] **Step 3: Инициализация `+0x04`**

Проверить, кто пишет `record+0x04` до первого scheduler-прохода (Client
SENV reader `0x120BDBC0`, host `GoldenLand.exe`, `calloc`):

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bdb80 --stop-address=0x120be150 "I:\Games\Златогорье-2\Client.dll" 2>$null
& $od -d --x86-asm-syntax=intel --no-show-raw-insn "I:\Games\Златогорье-2\Client.dll" 2>$null | Select-String -Pattern "0x04\]|\\+0x4"
```

Если по инструкциям не изолируется — записать `unverified`; для модели
порта использовать `next_ms = 0` (calloc) или текущую схему `schedule` на
первом update, зафиксировав выбор.

- [ ] **Step 4: Записать research**

Создать `docs/research/p8b10b-ambient-groups.md`:

```markdown
# P8-B10b — ambient groups research

Дата: 2026-12-12. Спека: `docs/specs/2026-12-12-p8b10b-ambient-groups-design.md`.

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4...AB5C16` | `0x12000000` |

Инструмент: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`.

## 1. Group-цикл `FUN_120bc5a4`

(подтверждённые инструкции + адреса; условия busy/window/idle-pick)

## 2. Group-ветка `FUN_120bd02c`

(cutoff/формула/условия; подтверждено или unverified)

## 3. `+0x04` init и mapping на `next_ms`

(факты; выбранная port-схема)

## 4. Outcome

- **A**: модель пиннится (loop-group parity + cutoff).
- **B**: пиннится group-gate, cutoff не пиннится.
- **C**: ничего сверх известного.
```

Заполнить SHA-256 фактически:

```powershell
Get-FileHash "I:\Games\Златогорье-2\Client.dll" -Algorithm SHA256
```

- [ ] **Step 5: Кодировка и коммит**

```powershell
$p='docs\research\p8b10b-ambient-groups.md'; $b=[IO.File]::ReadAllBytes($p); "nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
git add docs/research/p8b10b-ambient-groups.md
git commit -m "docs: extract P8-B10b ambient group scheduler"
```

---

### Task 2: Unit tests — group gate (TDD)

**Files:**
- Modify: `tests/audio/test_ambience.cpp`

**Interfaces:**
- Consumes: `Ambience`, `LvlEnvSound`, existing helpers `make_sound`, `make_loader`, `make_factory`, `fixed_random`, `run`.
- Produces: failing tests, задающие group-поведение.

- [ ] **Step 1: Расширить helpers**

В `make_loader` добавить `sounds/locations/water.wav`:

```cpp
        if (p == "sounds/locations/mech.wav" || p == "sounds/locations/bulk.wav" ||
            p == "sounds/locations/water.wav")
            return Bytes(p.begin(), p.end());
```

В `make_sound` добавить последний параметр `std::uint32_t group = 0` и
установить `sound.d = group;`:

```cpp
LvlEnvSound make_sound(std::string path, float x, float y, float field6, float vol_b,
                       float field7, std::uint32_t flags, std::uint32_t a = 10,
                       std::uint32_t b = 10, std::uint32_t group = 0) {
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
    sound.d = group;
    return sound;
}
```

- [ ] **Step 2: Добавить group-тесты**

В конец `tests/audio/test_ambience.cpp`:

```cpp
TEST_CASE("ambience starts only one loop from a group") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/mech.wav");

    ambience.update(0.0f, 0.0f, true, 1002);
    CHECK(log.size() == 1);
}

TEST_CASE("ambience group pick uses the injected random value") {
    for (const auto& [random_value, expected] :
         std::vector<std::pair<float, std::string>>{{0.1f, "sounds/locations/mech.wav"},
                                                    {0.6f, "sounds/locations/water.wav"}}) {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(random_value));
        ambience.apply({
            make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
            make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        });
        ambience.update(0.0f, 0.0f, true, 1000);
        ambience.update(0.0f, 0.0f, true, 1001);
        REQUIRE(log.size() == 1);
        CHECK(log[0].path == expected);
    }
}

TEST_CASE("ambience group pick can skip when the random index is out of range") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.8f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.empty());
}

TEST_CASE("ambience keeps non-group emitters independent of a group") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 100, 0x80),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 2);
}

TEST_CASE("ambience day gate blocks a night-only group pick") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81, 0, 40, 1)});
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.empty());
}
```

- [ ] **Step 3: Убедиться, что тесты падают**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*group*"
```

Expected: FAIL (открываются обе записи группы / нет поля `group`).

- [ ] **Step 4: Коммит тестов**

```powershell
git add tests/audio/test_ambience.cpp
git commit -m "test: define ambient group scheduling behavior (P8-B10b)"
```

---

### Task 3: Implement group gate (loop parity)

**Files:**
- Modify: `src/audio/include/gl/audio/ambience.hpp`
- Modify: `src/audio/src/ambience.cpp`

**Interfaces:**
- Consumes: tests из Task 2; `Mixer::is_active`, `schedule`, `update_mute`.
- Produces: `Emitter::group`; `service_lifecycle`/`start_emitter`/`process_groups`/`process_group`.

- [ ] **Step 1: Добавить поле и методы**

`ambience.hpp`, в `Emitter` после `flags`:

```cpp
        std::uint32_t group = 0;
```

В private после `update_mute`:

```cpp
    bool service_lifecycle(Emitter& emitter, std::uint64_t now_ms, bool day);
    void start_emitter(Emitter& emitter, std::uint64_t now_ms, bool day);
    void process_groups(std::uint64_t now_ms, bool day);
    void process_group(std::uint32_t group, std::uint64_t now_ms, bool day);
```

- [ ] **Step 2: Скопировать group в `apply`**

После `emitter.flags = sound.c;`:

```cpp
        emitter.group = sound.d;
```

- [ ] **Step 3: Вынести lifecycle/start**

Заменить тело `update(const Mixer::Listener&, ...)` и добавить методы:

```cpp
bool Ambience::service_lifecycle(Emitter& emitter, std::uint64_t now_ms, bool day) {
    if (emitter.handle == 0) return false;
    if (mixer_.is_active(emitter.handle)) {
        emitter.seen_active = true;
        update_mute(emitter, day);
        return true;
    }
    if (emitter.seen_active) {
        emitter.handle = 0;
        return false;
    }
    if (now_ms >= emitter.pending_deadline_ms) {
        mixer_.stop(emitter.handle);
        emitter.handle = 0;
        schedule(emitter, now_ms);
        return true;
    }
    return true;
}

void Ambience::start_emitter(Emitter& emitter, std::uint64_t now_ms, bool day) {
    if (gate_blocks(emitter.flags, day)) {
        emitter.next_ms = 1;
        return;
    }
    if (effect_volume_ <= 0.0f) {
        schedule(emitter, now_ms);
        return;
    }
    auto stream = factory_(emitter.bytes, emitter.format, emitter.loop, mixer_.output_rate());
    if (!stream) {
        gl::log(gl::LogLevel::warning, "ambience: cannot open stream");
        schedule(emitter, now_ms);
        return;
    }
    emitter.handle = mixer_.play_positional_stream(
        std::move(stream), emitter.x, emitter.y, emitter.inner, emitter.outer,
        emitter.gain * effect_volume_, emitter.z);
    if (emitter.handle == 0) {
        schedule(emitter, now_ms);
        return;
    }
    emitter.seen_active = false;
    emitter.muted = false;
    const std::uint64_t grace =
        std::max<std::uint64_t>(emitter.interval_min_ms, kPendingGraceFloorMs);
    const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
    emitter.pending_deadline_ms = (now_ms > maximum - grace) ? maximum : now_ms + grace;
    update_mute(emitter, day);
}

void Ambience::process_groups(std::uint64_t now_ms, bool day) {
    std::vector<std::uint32_t> seen;
    for (const Emitter& emitter : emitters_) {
        if (emitter.group == 0) continue;
        if (std::find(seen.begin(), seen.end(), emitter.group) != seen.end()) continue;
        seen.push_back(emitter.group);
        process_group(emitter.group, now_ms, day);
    }
}

void Ambience::process_group(std::uint32_t group, std::uint64_t now_ms, bool day) {
    std::size_t count = 0;
    bool busy = false;
    for (const Emitter& emitter : emitters_) {
        if (emitter.group != group) continue;
        ++count;
        if (emitter.handle != 0 || emitter.next_ms > prev_ms_) busy = true;
    }
    if (count == 0) return;
    if (busy) {
        for (Emitter& emitter : emitters_) {
            if (emitter.group != group) continue;
            if (prev_ms_ < emitter.next_ms && emitter.next_ms <= now_ms)
                start_emitter(emitter, now_ms, day);
        }
        return;
    }
    const float r = std::clamp(random_(), 0.0f, 1.0f);
    const std::size_t pick = static_cast<std::size_t>(
        std::llround(static_cast<double>(count) * static_cast<double>(r)));
    if (pick >= count) return;
    std::size_t index = 0;
    for (Emitter& emitter : emitters_) {
        if (emitter.group != group) continue;
        if (index != pick) {
            ++index;
            continue;
        }
        if (emitter.next_ms > now_ms) return;
        if (emitter.next_ms < prev_ms_) {
            schedule(emitter, now_ms);
            return;
        }
        start_emitter(emitter, now_ms, day);
        return;
    }
}
```

В `update(const Mixer::Listener&, ...)` заменить цикл:

```cpp
void Ambience::update(const Mixer::Listener& listener, bool day, std::uint64_t now_ms) {
    mixer_.set_listener(listener);
    if (!have_prev_) {
        have_prev_ = true;
        prev_ms_ = now_ms;
        for (Emitter& emitter : emitters_) schedule(emitter, now_ms);
        mixer_.collect();
        return;
    }
    for (Emitter& emitter : emitters_) {
        if (emitter.group == 0) continue;
        service_lifecycle(emitter, now_ms, day);
    }
    for (Emitter& emitter : emitters_) {
        if (emitter.group != 0) continue;
        if (service_lifecycle(emitter, now_ms, day)) continue;
        if (emitter.next_ms > now_ms) continue;
        if (emitter.next_ms < prev_ms_) {
            schedule(emitter, now_ms);
            continue;
        }
        start_emitter(emitter, now_ms, day);
    }
    process_groups(now_ms, day);
    prev_ms_ = now_ms;
    mixer_.collect();
}
```

- [ ] **Step 4: Прогнать focused-тесты**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe
```

Expected: все тесты зелёные, включая новые group-кейсы.

- [ ] **Step 5: Коммит**

```powershell
git add src/audio/include/gl/audio/ambience.hpp src/audio/src/ambience.cpp
git commit -m "feat: model ambient group scheduling (P8-B10b)"
```

---

### Task 4: 60 s cutoff (conditional on Task 1 Outcome A)

**Files:**
- Modify: `src/audio/src/ambience.cpp`
- Modify: `tests/audio/test_ambience.cpp`
- Modify: `docs/research/p8b10b-ambient-groups.md`

**Interfaces:**
- Consumes: `Emitter::group`, `interval_min_ms`, `prev_ms_`, `random_`.
- Produces: `apply_group_cutoff` (если Outcome A) или docs residual (Outcome B/C).

- [ ] **Step 1: Проверить outcome Task 1**

Если Outcome B/C: добавить в research residual «cutoff не пиннится/не
моделируется; для loop a=0 эквивалент `schedule(now)`»; пропустить Steps
2–4; коммит docs. Если Outcome A — продолжить.

- [ ] **Step 2: Unit-тест cutoff**

Добавить в `test_ambience.cpp`:

```cpp
TEST_CASE("ambience group cutoff postpones an overdue member") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.5f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x1, 25, 40, 1)});
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    ambience.update(0.0f, 0.0f, false, 100000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 101249);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 101250);
    REQUIRE(log.size() == 1);
}
```

Ожидание: day-гейт ставит `next=1`; на night-update `next < prev`, cutoff
даёт `next = now + round(2500*0.5) = now + 1250`; старт только на `101250`.

- [ ] **Step 3: Реализовать cutoff**

В `process_group` (idle pick) заменить `schedule` для `next_ms < prev_ms_`
на функцию (busy-ветка стартует только окно `prev < next <= now`, cutoff
там не применяется):

```cpp
bool Ambience::group_cutoff(Emitter& emitter, std::uint64_t now_ms) {
    if (emitter.group == 0) return false;
    std::int64_t min_gap = static_cast<std::int64_t>(now_ms);
    for (const Emitter& other : emitters_) {
        if (other.group != emitter.group) continue;
        const std::int64_t gap = static_cast<std::int64_t>(now_ms) -
                                 static_cast<std::int64_t>(other.next_ms);
        if (gap < min_gap) min_gap = gap;
    }
    if (min_gap <= 60000) return false;
    const float r = std::clamp(random_(), 0.0f, 1.0f);
    const std::uint64_t extra = static_cast<std::uint64_t>(
        std::llround(static_cast<double>(emitter.interval_min_ms) * static_cast<double>(r)));
    emitter.next_ms = now_ms + extra;
    return true;
}
```

Объявить в `ambience.hpp`; в group-ветках:

```cpp
        if (emitter.next_ms < prev_ms_) {
            if (!group_cutoff(emitter, now_ms)) schedule(emitter, now_ms);
            return;
        }
```

- [ ] **Step 4: Прогнать тесты**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe
```

- [ ] **Step 5: Коммит**

```powershell
git add src/audio/include/gl/audio/ambience.hpp src/audio/src/ambience.cpp tests/audio/test_ambience.cpp docs/research/p8b10b-ambient-groups.md
git commit -m "feat: model P8-B10b group interval cutoff"
```

При Outcome B/C — только docs:

```powershell
git add docs/research/p8b10b-ambient-groups.md
git commit -m "docs: record P8-B10b group cutoff residual"
```

---

### Task 5: Real-data test `l12_1` / `l1_2`

**Files:**
- Create: `tests/audio/test_ambience_real.cpp`
- Modify: `tests/audio/CMakeLists.txt`

**Interfaces:**
- Consumes: `GameVfs`, `parse_lvl`, `LvlEnvSound::d`, `Ambience`, `Mixer`.
- Produces: real-тест, подтверждающий одного группового участника на уровнях.

- [ ] **Step 1: Написать real-тест**

`tests/audio/test_ambience_real.cpp`:

```cpp
#include "gl/assets/lvl.hpp"
#include "gl/assets/vfs.hpp"
#include "gl/audio/ambience.hpp"
#include <cstdlib>
#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>

using namespace gl::audio;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

class StubStream : public StreamSource {
  public:
    int pull(std::int16_t* out, int frames) override {
        for (int f = 0; f < frames; ++f) {
            out[f * 2] = 1000;
            out[f * 2 + 1] = 1000;
        }
        return frames;
    }
    bool finished() const override { return false; }
    void request_stop() override {}
};

void run_level(const char* dir, const char* virtual_path) {
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto data = vfs->read(virtual_path);
    REQUIRE(data.has_value());
    auto lvl = gl::assets::parse_lvl(data.value());
    REQUIRE(lvl.has_value());

    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<std::string> opened;
    FileLoader loader = [](std::string_view p) -> gl::Result<gl::assets::Bytes> {
        return gl::assets::Bytes(p.begin(), p.end());
    };
    StreamFactory factory =
        [&opened](std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat, bool,
                  int) -> std::shared_ptr<StreamSource> {
        opened.emplace_back(bytes->begin(), bytes->end());
        return std::make_shared<StubStream>();
    };
    Ambience ambience(mixer, loader, factory, [] { return 0.0f; });
    ambience.apply(lvl->environment.sounds);
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);

    std::size_t group_records = 0;
    std::size_t due_non_group = 0;
    for (const auto& sound : lvl->environment.sounds) {
        if (sound.path.empty() || sound.field7 <= 0.0f) continue;
        if (sound.d != 0) {
            ++group_records;
            continue;
        }
        if ((sound.c & 0x80u) != 0 || sound.a == 0) ++due_non_group;
    }
    REQUIRE(group_records > 0);
    CHECK(opened.size() == due_non_group + 1);
}
} // namespace

TEST_CASE("ambience real: group levels play one member per group" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    SUBCASE("l12_1") { run_level(dir, "levels/lvl/l12_1.lvl"); }
    SUBCASE("l1_2") { run_level(dir, "levels/lvl/l1_2.lvl"); }
}
```

- [ ] **Step 2: Зарегистрировать в CMake**

`tests/audio/CMakeLists.txt`, в `gl_audio_real_tests` добавить
`test_ambience_real.cpp`:

```cmake
add_executable(gl_audio_real_tests
    test_real_main.cpp
    test_audio_stream_real.cpp
    test_ambience_real.cpp
)
```

- [ ] **Step 3: Собрать и прогнать**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build --target gl_audio_real_tests
build\bin\gl_audio_real_tests.exe --test-case="*group levels*" --success
```

Expected: PASS; `l12_1` — 5 opened (4 due loop non-group + 1 group),
`l1_2` — 3 (2 due loop non-group + 1 group). Non-loop non-group records
(`a>0`, one-shot) are scheduled `now+interval` on the first update and are
not due at the second update, so they are excluded from the expectation.

- [ ] **Step 4: Коммит**

```powershell
git add tests/audio/test_ambience_real.cpp tests/audio/CMakeLists.txt
git commit -m "test: verify ambient group parity on l12_1/l1_2 (P8-B10b)"
```

---

### Task 6: Closure — D-137, docs, full ctest

**Files:**
- Modify: `docs/DECISIONS.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/research/parity-audit-p8-2026-12-10.md`

**Interfaces:**
- Consumes: результаты Tasks 1–5.
- Produces: закрытый/частичный P8-B10b, обновлённые доки, зелёный полный ctest.

- [ ] **Step 1: Добавить D-137**

```markdown
| D-137 | 2026-12-12 | P8-B10b ambient groups: the Client `FUN_120bc5a4` group pass collects unique nonzero `+0x38` ids; when a group has an active or future member it starts the matured window (`prev < next <= now`), otherwise it picks one member with `ROUND(count*rand/32768)` and applies the day/night gate. `Ambience` now carries `Emitter::group` and mirrors this for group emitters; non-group scheduling is unchanged. Campaign levels `l12_1` (4 water loops) and `l1_2` (2 sverch loops) now play one group member instead of all. [Cutoff clause per Task 1 outcome.] | Extracted from `Client.dll` group loop/`FUN_120bd02c`; closes the P8-B10 sweep follow-up. Research `docs/research/p8b10b-ambient-groups.md`. |
```

Если Outcome B/C — добавить residual clause: cutoff unverified/not modeled.

- [ ] **Step 2: STATUS/PROJECT/matrix/audit**

- STATUS: новая секция `## P8-B10b — ambient groups (completed 2026-12-12)`
  с outcome, тестами, residual; закрыть `P8-B10b` в Open Questions (или
  оставить partial при Outcome C).
- PROJECT: P8 row — `P8-B10b closed 2026-12-12 (D-137)`.
- matrix P8-8: group `+0x38` — modeled (loops), cutoff per outcome.
- audit backlog: B10b closed/partial.

- [ ] **Step 3: Собрать всё**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build
```

- [ ] **Step 4: Полный ctest**

```powershell
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: все тесты зелёные (было 23; число кейсов растёт, executables — 23
или 24 с новым real-тестом в существующем `gl_audio_real_tests`). Записать
реальное время в STATUS.

- [ ] **Step 5: Кодировка и коммит**

```powershell
foreach ($p in 'docs\DECISIONS.md','docs\STATUS.md','docs\PROJECT.md','docs\research\parity-matrix.md','docs\research\p8b10b-ambient-groups.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md docs/research/parity-matrix.md docs/research/parity-audit-p8-2026-12-10.md docs/research/p8b10b-ambient-groups.md
git commit -m "docs: close P8-B10b ambient groups"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** research → Task 1; unit → Task 2; implementation →
  Task 3; 60 s cutoff → Task 4; real-data → Task 5; closure → Task 6.
- **Placeholders:** условная ветка Task 4 задана явно (Outcome A/B/C);
  остальные шаги содержат полный код/команды.
- **Type consistency:** `Emitter::group` (`std::uint32_t`), `sound.d`
  (`std::uint32_t`), `service_lifecycle`/`start_emitter`/`process_group*`
  сигнатуры согласованы.
- **Mapping decisions:** `next_ms` инициализируется текущей схемой
  `schedule` на первом update (не calloc `0`); разница с оригиналом
  (первый проход cutoff) фиксируется в research. `busy` включает pending
  `handle != 0` (port-mapping вместо `ChannelIsActive`).
