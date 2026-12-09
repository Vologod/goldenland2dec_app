# P8c Positional / 3D Ambient Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Воспроизводить позиционные источники из `BLK_SENV` (`LvlEnvironment.sounds`) с 3D-затуханием/панорамой относительно слушателя-камеры, гейтингом по радиусу/дню-ночи/интервалам, как в оригинале.

**Architecture:** `render` даёт центр камеры в мировых координатах (listener). SDL-free `audio`: `Mixer` получает spatial stream-голоса (мировая позиция, радиус, per-frame distance-gain + L/R pan относительно snapshot listener); `audio::Ambience` управляет эмиттерами из `LvlEnvSound` (активация/интервалы/приоритет). `glgame` подаёт listener из камеры каждый кадр. Research Task 1 фиксирует маппинг записи/модель DARE.

**Tech Stack:** C++20, CMake+Ninja, SDL2 (render/app/tools), vendored stb_vorbis, doctest.

Research/spec: `docs/research/p8c-positional-audio.md`, `docs/specs/2026-12-09-p8c-positional-audio-design.md`, **D-121**.

## Global Constraints

- C++20, CMake+Ninja, clang, `-Wall -Wextra -Werror`.
- Слои вниз: `assets` ← `audio` ← `platform`/`tools`; `audio`/`assets` SDL-free; SDL только `platform`/`render`/`app`/`ui`/`tools`.
- Новых внешних зависимостей нет.
- Аудио-поток: без аллокаций/блокировок; listener/позиции обновляются через atomic snapshot; stream-голоса retire через `Mixer::collect()` на main (как P8b).
- Listener = **камера** (подтверждено `Client.dll FUN_120bcd1c`): центр вьюпорта в мире; ориентация изо-вида фиксирована.
- Research-first: точные маппинг/attenuation/pan/interval/priority из оригинала; provisional (spec §7) — только с записью в DECISIONS/STATUS, если не извлекается.
- Коммиты на `main`, per-task, как разрешено в сессии. Документы UTF-8 без BOM, `nul=0`.
- Полный `ctest` — контроллер.

---

### Task 1: Parity research (docs)

**Files:**
- Create: `docs/research/p8c-positional-audio.md`

**Interfaces:** Produces факты для Tasks 3–5 (listener-единицы, маппинг 48B→0x3c, attenuation/pan, интервалы, приоритет).

- [ ] **Step 1: Снять факты из `Client.dll`** (llvm-objdump/Ghidra; SHA/ImageBase/VA/RVA/инструмент; декомпил-корпус `.local/decomp/client/decompiled.c`):
  1. `FUN_120bcd1c` (RVA `0xbcd1c`) / `FUN_120bd02c`: активация, attenuation, pan, listener (`+0x38/+0x3c`, `+0x44/+0x50/+0x5c`), `_DAT_12131dcc/dc8/de0`, `DAT_12131dd0`.
  2. In-memory запись (stride `0x3c`): pos `+0xc/+0x10/+0x14`, radius `+0x28`, flags `+0x34` (бит `0x40`, биты `1/2` день/ночь), timing `+0x4/+0x74/+0x78`, приоритет/канал.
  3. Маппинг 48-байт `BLK_SENV`-записи (`x,y,z,radius,vol_a,vol_b,field6,field7,a,b,c,d`) → 0x3c. Подтвердить на `l1_1` (4 записи).
  4. Как записи заполняются из `BLK_SENV`; если не статически — пометить unverified + live-оракул.
  5. DARE 3D: `Set3DPosition`/`Set3DFactors(-1,1,1)`/`Apply3D`/`ChannelSet3DPosition`/`SamplePlay3DEx`/`StreamPlay`; rolloff/min/max distance, единицы.
  Невыводимое — пометить unverified + provisional из spec §7; расхождения — в DECISIONS.

- [ ] **Step 2: Проверка кодировки**

```powershell
git diff --check
$b=[System.IO.File]::ReadAllBytes((Resolve-Path docs/research/p8c-positional-audio.md)); "nul={0} head={1:X2}" -f (($b|?{$_ -eq 0}).Count),$b[0]
```

Expected: нет NUL, `head=23` (нет BOM).

- [ ] **Step 3: Commit**

```powershell
git add docs/research/p8c-positional-audio.md
git commit -m "docs: research P8c positional audio parity"
```

---

### Task 2: listener = центр камеры (render helper)

**Files:**
- Modify: `src/render/include/gl/render/camera.hpp`
- Modify: `src/render/src/camera.cpp`
- Test: `tests/render/test_camera.cpp`

**Interfaces:**
- Produces:
```cpp
struct CameraWorld { float x = 0.0f; float y = 0.0f; };
CameraWorld camera_world_center(const Camera& camera, int screen_w, int screen_h);
```

- [ ] **Step 1: Падающий тест**

```cpp
TEST_CASE("camera world center is viewport center in world units") {
    gl::render::Camera cam; cam.x = 100.0f; cam.y = 50.0f; cam.zoom = 1.0f;
    auto c = gl::render::camera_world_center(cam, 200, 100);
    CHECK(c.x == 200.0f); // 100 + 200/2/1
    CHECK(c.y == 100.0f); // 50 + 100/2/1
    cam.zoom = 2.0f;
    auto c2 = gl::render::camera_world_center(cam, 200, 100);
    CHECK(c2.x == 150.0f); // 100 + 200/2/2
    CHECK(c2.y == 75.0f);  // 50 + 100/2/2
}
```

- [ ] **Step 2: Добавить тест, убедиться, что падает** (build → нет `camera_world_center`).

- [ ] **Step 3: Реализовать** в `camera.cpp`:

```cpp
CameraWorld camera_world_center(const Camera& camera, int screen_w, int screen_h) {
    const float z = camera.zoom > 0.0f ? camera.zoom : 1.0f;
    return CameraWorld{camera.x + static_cast<float>(screen_w) / (2.0f * z),
                       camera.y + static_cast<float>(screen_h) / (2.0f * z)};
}
```

- [ ] **Step 4: Прогнать**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"; $env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build
build\bin\camera_tests.exe --test-case="*world center*"
```

- [ ] **Step 5: Commit**

```powershell
git add src/render/include/gl/render/camera.hpp src/render/src/camera.cpp tests/render/test_camera.cpp
git commit -m "feat: add camera world center listener helper"
```

---

### Task 3: spatial stream voices в `Mixer`

**Files:**
- Modify: `src/audio/include/gl/audio/mixer.hpp`
- Modify: `src/audio/src/mixer.cpp`
- Test: `tests/audio/test_mixer.cpp` (add spatial cases)

**Interfaces:**
- Consumes: `StreamSource`, existing `Mixer` handles/retire from P8b.
- Produces:
```cpp
void set_listener(float world_x, float world_y);            // main thread; atomic snapshot
void set_listener_orientation(float dir_x, float dir_y);    // fixed for iso; optional
VoiceHandle play_positional_stream(std::shared_ptr<StreamSource> stream,
                                   float world_x, float world_y,
                                   float inner_radius, float outer_radius,
                                   float gain = 1.0f);
```

(Live mapping: outer distance = `LvlEnvSound.field7` (client gate `+0x28`);
inner full-volume radius = `LvlEnvSound.radius` (field3, `+0x18`).)

- [ ] **Step 1: Тесты (fake stream, listener, radius/pan)**

Добавить в `tests/audio/test_mixer.cpp`:
- `positional voice inside radius is audible`: fake stream constant 1000; listener (0,0); source (0,0), inner=5, outer=100 → output ~1000.
- `positional voice outside radius is silent`: source (200,0), inner=5, outer=100 → output 0.
- `positional voice pans right`: listener (0,0), source (50,0), inner=5, outer=100, stereo → right channel > left.
- `positional voice fades with distance`: source (50,0), inner=5, outer=100 → amplitude between 0 and 1000 (documented linear `att = clamp(1 - (d-inner)/(outer-inner),0,1)`).
(Модель provisional из spec §7; research Task 1 может уточнить константы — тесты допускают пересчёт.)

- [ ] **Step 2: Реализовать (snapshot listener, per-frame gain/pan)**

- `Voice` доп. поля: `bool positional=false; float world_x,world_y,inner_radius,outer_radius,base_gain;`.
- `Command` доп.: `kind=start_positional`, `world_x/world_y/inner_radius/outer_radius`.
- `Mixer` атомики: `std::atomic<float> listener_x_, listener_y_`; `set_listener` store.
- В `mix` (chunk): для positional-голоса:
  - `dx = world_x - listener_x`, `dy = ...`; `d = sqrt(dx*dx+dy*dy)`;
  - `if (d >= outer_radius) skip` (silent; no output);
  - `att = (d <= inner_radius) ? 1 : clamp(1 - (d-inner_radius)/(outer_radius-inner_radius), 0, 1)` (outer>inner; если outer<=inner — `att = (d<outer?1:0)`); documented approximation (DARE curve unverified);
  - `pan = clamp(dx / outer_radius, -1, 1)`; `l = att*base_gain*sqrt((1-pan)/2)`, `r = att*base_gain*sqrt((1+pan)/2)` (equal-power);
  - применить `l/r` к stereo-сэмплам стрима (split L/R), master — как обычно.
  - Не-positional стримы — без изменений.
- `std::sqrt` в mix допустим (RT), без аллокаций.

- [ ] **Step 3: Прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*mixer*"
build\bin\gl_audio_tests.exe
```

- [ ] **Step 4: Commit**

```powershell
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp tests/audio/test_mixer.cpp
git commit -m "feat: add positional stream voices to mixer"
```

---

### Task 4: `Ambience` контроллер

**Files:**
- Create: `src/audio/include/gl/audio/ambience.hpp`
- Create: `src/audio/src/ambience.cpp`
- Modify: `src/audio/CMakeLists.txt`
- Test: `tests/audio/test_ambience.cpp`
- Modify: `tests/audio/CMakeLists.txt`

**Interfaces:**
- Consumes: `Mixer` (spatial), `resolve_audio_path`, `StreamSource`/`open_stream`, `LvlEnvSound`.
- Produces:
```cpp
using FileLoader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;
using StreamFactory = std::function<std::shared_ptr<StreamSource>(
    std::shared_ptr<const gl::assets::Bytes>, StreamFormat, bool, int)>;
class Ambience {
  public:
    Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory = {});
    void apply(const std::vector<gl::assets::LvlEnvSound>& sounds);
    void update(float listener_x, float listener_y, bool day);
    void stop();
};
```

- [ ] **Step 1: Тесты (fake streams, synthetic records)**

`tests/audio/test_ambience.cpp`:
- `applies only positional records with a resolvable path` (fake loader returns bytes for `sounds/locations/mech.wav`, none for `bulk.wav`); assert factory called only for resolvable.
- `starts a positional voice when listener is inside radius` (record at (0,0) radius 100; update(0,0,day=true) → mixer gets a positional voice; fake stream `pulled>0` after mix).
- `does not start outside radius` (update(500,500) → no active voice / pulled 0).
- `day/night gating` (record with day flag: proxy semantics per research; if unverified, tests gate on `field`/`a,b,c` as documented). Keep deterministic.
- `stop` requests stop on fakes.

(Точная семантика флагов — из research Task 1; до подтверждения использовать provisional mapping из spec/DECISIONS, отражённое в тестах.)

- [ ] **Step 2: Реализовать**

- `apply`: для каждой записи с непустым `path` и `field7 > 0` — резолв, создать loop-стрим через factory, `play_positional_stream(..., x, y, /*inner=*/radius, /*outer=*/field7, /*gain=*/vol_a)`; сохранить handle+record. Не резолвится — warning, пропуск.
- `update`: `mixer.set_listener(listener_x, listener_y)`; spatial-миксер сам даёт att=0 вне `outer=field7`; отдельный старт/стоп не обязателен (loop держим). День/ночь — гейт по `c`-битам `0x1`(ночь)/`0x2`(день) из research (на l1_1 не выставлены) через `set_gain(handle, 0/vol_a)`.
- `stop`: `mixer.stop` всех handle, `collect`.
- Лимит/приоритет каналов — общий пул (research не подтвердил отдельную модель).
- Volumes: base = `vol_a` (clamp 0..1); `vol_b`/`field6` и точная кривая DARE — недоступны, документированное ограничение (STATUS/spec §14).

- [ ] **Step 3: Прогнать**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe --test-case="*ambience*"
build\bin\gl_audio_tests.exe
```

- [ ] **Step 4: Commit**

```powershell
git add src/audio/include/gl/audio/ambience.hpp src/audio/src/ambience.cpp src/audio/CMakeLists.txt tests/audio/test_ambience.cpp tests/audio/CMakeLists.txt
git commit -m "feat: add positional Ambience controller"
```

---

### Task 5: glgame integration + docs

**Files:**
- Modify: `tools/glgame/main.cpp`
- Modify: `docs/research/p8c-positional-audio.md` (если нужно дополнить)
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`

- [ ] **Step 1: Members + init**

В `class Game`, рядом с `soundscape_`, добавить `std::unique_ptr<gl::audio::Ambience> ambience_;` (после `soundscape_`, до `audio_device_`).
В `init_audio()` после создания `soundscape_`:
```cpp
ambience_ = std::make_unique<gl::audio::Ambience>(
    *mixer_,
    [this](std::string_view p) -> gl::Result<gl::assets::Bytes> { return vfs_.read(p); });
apply_level_audio();  // добавить apply звуков в существующий helper
```
Расширить `apply_level_audio()`: после `soundscape_->apply(...)` вызвать
`if (ambience_) ambience_->apply(level_->level().environment.sounds);`

- [ ] **Step 2: Per-frame listener + update**

В `run_interactive()` рядом с `soundscape_->update()`:
```cpp
if (ambience_) {
    const auto center = gl::render::camera_world_center(
        level_->camera(), viewport_width_, viewport_height_);
    ambience_->update(center.x, center.y,
        gl::game::day_night_factor(calendar_.now()) >= 0.5);
}
```
(тип `viewport_width_/height_` уже есть в Game).

- [ ] **Step 3: stop везде**

`load_level()` (уже стопит soundscape) — добавить `if (ambience_) ambience_->stop();`. ESC→меню и выход — аналогично (`ambience_->stop()` рядом с `soundscape_->stop()`).

- [ ] **Step 4: Docs**

`docs/STATUS.md` — секция P8c вверху (задача, spec/plan/research, D-121, реализовано, focused-проверка фактическим выводом, статус `in progress`/manual gate open, Open Questions: точная DARE-модель/семантика полей).
`docs/PROJECT.md` — P8 row: P8c implemented; P8d remains.

- [ ] **Step 5: Focused (не полный ctest)**

```powershell
cmake --build build
build\bin\gl_audio_tests.exe
build\bin\camera_tests.exe
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_audio_real_tests.exe
build\bin\glgame.exe --help
```

- [ ] **Step 6: Commit**

```powershell
git add tools/glgame/main.cpp docs/research/p8c-positional-audio.md docs/STATUS.md docs/PROJECT.md
git commit -m "feat: wire positional ambience to camera listener in glgame"
```

---

## Self-Review (проверено автором плана)

- **Spec coverage:** §4 → Task 1; §6 → Task 2; §7/§9 → Task 3; §8 → Task 4; §10 → Task 5; §11-12 тесты распределены; §13 файлы.
- **Placeholders:** нет TBD/TODO; ключевой код приведён; точная семантика/константы — research Task 1 (provisional задокументирован).
- **Type consistency:** `CameraWorld/camera_world_center`, `Mixer::{set_listener,play_positional_stream}`, `Ambience::{apply,update,stop}`, `LvlEnvSound` согласованы.
- **Порядок:** research → camera helper → mixer spatial → ambience → glgame.
- **Риск:** точная DARE-модель/маппинг полей может быть невыводима — provisional linear+equal-power, фиксация в DECISIONS; тесты спроектированы допускать уточнение констант.
