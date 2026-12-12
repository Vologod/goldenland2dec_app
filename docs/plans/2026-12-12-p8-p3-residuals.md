# P8 P3 residual package — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Закрыть остаток P8 (B4/B6/B8/B10/B11/B15): доказать поведение оригинала, реализовать общую rolloff-формулу и `speak_vol`, провести group-sweep, переименовать tool-поле и обновить паритет-доки.

**Architecture:** Research-задачи (B4/B6) дают evidence в `docs/research/p8-p3-residuals.md`; B8 добавляет `rolloff` в `Mixer::Listener` и использует формулу DS3D; B10 — real-data тест по всем 175 `.lvl`; B11 — чтение `gv_sound_speak_vol` и gain диалогового голоса в `glgame`; B15 — переименование поля `gl_live_capture`. Один plan = шесть задач + closure.

**Tech Stack:** C++20, CMake+Ninja, doctest, SDL2-free `audio` слой, `llvm-objdump`/`llvm-strings` (i686 PE), `GameVfs`+`parse_lvl`.

## Global Constraints

- Только оригинал — источник истины (`Client.dll`, `dare.dll`, `dsound.dll`); «правдоподобные» догадки запрещены. Факты — в `docs/research/` с файлом, SHA-256, RVA/offset, инструментом.
- Production-код меняется только в B8 и (при Outcome A) B11; B4/B6/B10/B15 — research/доки/тест (B10 может дать follow-up).
- Слои только вниз; SDL только в `platform/app/render/ui/tools`.
- Без комментариев в коде без необходимости. Имена: типы `PascalCase`, функции/переменные `snake_case`.
- Docs — UTF-8 без BOM; проверять `nul=0`, `bom=False`; markdown писать через `write`/`edit`, не здесь-строками PowerShell.
- Тесты: focused после каждой задачи; полный `ctest` — один раз в closure. `GL_GAME_DIR` обязателен для real-тестов (иначе skip/exit 77).
- Закрытый `glgame.exe` перед build (иначе Permission denied).
- Manual audible gates B8/B11 — пользователь; агент pass не подтверждает.
- Не коммитить данные игры, ключи, DRM; коммит после каждой задачи.

**Toolchain (обязательно в каждой PowerShell-команде):**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$st="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-strings.exe"
```

---

### Task 1: B4 — `MusicHandleEvents` callcheck

**Files:**
- Modify: `docs/research/p8-p3-residuals.md` (создать)
- Modify: `docs/research/parity-matrix.md` (P8-7 caveat)

**Interfaces:**
- Consumes: ничего.
- Produces: research-раздел B4 с адресами ссылок (или их отсутствием) и outcome A/B/C.

- [ ] **Step 1: Собрать toolchain-переменные**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
```

- [ ] **Step 2: Найти все ссылки на thunk и IAT в коде**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn "I:\Games\Златогорье-2\Client.dll" 2>$null |
    Select-String -Pattern "120d250e|120f501c"
```

Expected: единственная строка `120d250c: jmp dword ptr [0x120f501c]` (сам thunk); других инструкций нет.

- [ ] **Step 3: Найти указатели в data-секциях**

```powershell
& $od -s -j .rdata -j .data -j .data1 "I:\Games\Златогорье-2\Client.dll" 2>$null |
    Select-String -Pattern "1c 50 0f 12|0e 25 0d 12|1c50 0f12|0e25 0d12"
```

Expected: пусто (нет dword-указателей на IAT `0x120F501C` или thunk `0x120D250E`).

- [ ] **Step 4: Проверить host/Server**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn "I:\Games\Златогорье-2\GoldenLand.exe" 2>$null |
    Select-String -Pattern "120d250e|120f501c"
& $st -t x "I:\Games\Златогорье-2\GoldenLand.exe" 2>$null | Select-String -Pattern "MusicHandleEvents"
& $st -t x "I:\Games\Златогорье-2\Server.dll" 2>$null | Select-String -Pattern "MusicHandleEvents"
```

Expected: ничего (host/Server не импортируют и не вызывают). Client IAT-имя — через `llvm-objdump -p | Select-String MusicHandleEvents`.

- [ ] **Step 5: Записать research**

Создать `docs/research/p8-p3-residuals.md` с разделом `## B4 — MusicHandleEvents`:

```markdown
# P8 P3 residual package — research

Дата: 2026-12-12. Спека: `docs/specs/2026-12-12-p8-p3-residuals-design.md`.

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | (из `Get-FileHash`) | `0x12000000` |
| `dare.dll` | (из `Get-FileHash`) | `0x10000000` |
| `dsound.dll` | (из docs `p8d-ds3d-distance-pan.md`) | `0x51080000` |

Инструмент: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`,
`llvm-strings -t x`, `llvm-objdump -p/-s`.

## B4 — MusicHandleEvents

- IAT: `0x120F501C` (`MusicHandleEvents@0`), thunk `0x120D250C`/`0x120D250E`.
- Code refs (`objdump -d`): WndProc `0x120C99D8` на сообщении `0x8001`
  (`:120c99ed cmp edi,0x8001`) → `0x120C9BDA call 0x120C13F4` →
  `0x120C13F4 jmp 0x120D250C` → `jmp dword ptr [0x120F501C]`.
- Install: `0x12026289 mov [ebp+0x4780],0x120C99D8`; host/Server — нет
  импорта/ссылок.
- Producer сообщения `0x8001` — unverified (только корреляция в `dare.dll`).
- Outcome: **B — импорт вызывается через WndProc `0x8001`** (не A);
  порт `MusicHandleEvents` не вызывает; нужен ли порту servicing `0x8001`
  — отдельная задача; код не меняется.
```

Заполнить SHA-256 фактически:

```powershell
Get-FileHash "I:\Games\Златогорье-2\Client.dll" -Algorithm SHA256
Get-FileHash "I:\Games\Златогорье-2\dare.dll" -Algorithm SHA256
```

- [ ] **Step 6: Обновить matrix**

В `docs/research/parity-matrix.md` строка P8-7: убрать caveat `MusicHandleEvents → P8-B4`, заменить на `MusicHandleEvents called via WndProc 0x8001 (B4, research p8-p3-residuals.md)`, не `dead import`.

- [ ] **Step 7: Проверить кодировку и закоммитить**

```powershell
$p='docs\research\p8-p3-residuals.md'; $b=[IO.File]::ReadAllBytes($p); "nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
git add docs/research/p8-p3-residuals.md docs/research/parity-matrix.md
git commit -m "docs: close P8-B4 MusicHandleEvents import check"
```

---

### Task 2: B6 — DARE extra arguments naming

**Files:**
- Modify: `docs/research/p8-p3-residuals.md`
- Modify: `docs/research/parity-matrix.md` (P8-10 caveat)

**Interfaces:**
- Consumes: toolchain-переменные; файл из Task 1.
- Produces: раздел B6 с ролями аргументов `SamplePlay3DEx@32` (a1..a8) и `StreamPlay@16` (a1..a4).

- [ ] **Step 1: Дизасм `SamplePlay3DEx@32`**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10005570 --stop-address=0x10005720 "I:\Games\Златогорье-2\dare.dll" 2>$null
& $od -s -j .rdata "I:\Games\Златогорье-2\dare.dll" 2>$null | Select-String -Pattern "26758"
```

Expected заготовка (проверить по дизасму): формат `DARE_SamplePlay3DEx( handle = 0x%08x, volume = %d, loop = %d )` печатает `arg1` (handle), `arg7` (volume), `arg8` (loop); args 2..6 в формат не входят — проверить, используются ли они дальше по телу (`Select-String` по `[esp + 0x..]`).

- [ ] **Step 2: Дизасм `StreamPlay@16`**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10007340 --stop-address=0x100074a0 "I:\Games\Златогорье-2\dare.dll" 2>$null
& $od -s -j .rdata "I:\Games\Златогорье-2\dare.dll" 2>$null | Select-String -Pattern "26a1c"
```

Expected заготовка: формат `DARE_StreamPlay( handle = 0x%08x, flush = %d, flags = 0x%08x )` (3 из 4); определить 4-й аргумент по `ret 0x10` и по Client-push (`0x120BFAC2`–`D0`: handle, 1, flags, vol) — 4-й = volume.

- [ ] **Step 3: Сверить Client call-sites**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf980 --stop-address=0x120bfb30 "I:\Games\Златогорье-2\Client.dll" 2>$null
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd480 --stop-address=0x120bd520 "I:\Games\Златогорье-2\Client.dll" 2>$null
```

Записать, какие слоты реально передаются (loop/flags/volume/pos).

- [ ] **Step 4: Дописать research-раздел B6**

```markdown
## B6 — DARE extra arguments

- `_DARE_SamplePlay3DEx@32` (`0x10005570`): ret `0x20` (8 args).
  Format `0x10026758` prints handle=arg1, volume=arg7, loop=arg8.
  Args 2..6: (результат проверки — unused/reserved, с адресами).
- `_DARE_StreamPlay@16` (`0x10007340`): ret `0x10` (4 args).
  Format `0x10026A1C` prints handle=arg1, flush=arg2, flags=arg3;
  arg4 = volume (Client `0x120BFAC2..D0` pushes handle,1,flags,vol).
- Client `0x120BF9BF/A42` (SamplePlay3DEx), `0x120BFACA..D0` (StreamPlay).
- Outcome: extras named; семантического пробела в порте нет (или завести
  follow-up при находке).
```

- [ ] **Step 5: Обновить matrix P8-10**

Убрать `P8-B6` из caveat, заменить на `extra args named (B6)`.

- [ ] **Step 6: Кодировка и коммит**

```powershell
$p='docs\research\p8-p3-residuals.md'; $b=[IO.File]::ReadAllBytes($p); "nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
git add docs/research/p8-p3-residuals.md docs/research/parity-matrix.md
git commit -m "docs: name P8-B6 DARE extra arguments"
```

---

### Task 3: B8 — general rolloff formula

**Files:**
- Modify: `src/audio/include/gl/audio/mixer.hpp`
- Modify: `src/audio/src/mixer.cpp`
- Test: `tests/audio/test_mixer.cpp`

**Interfaces:**
- Consumes: `Mixer::Listener`, `set_listener`, `play_positional_stream`, `mix`.
- Produces: `Mixer::Listener::rolloff` (`float`, default `1.0f`); `listener_rolloff_` (atomic) для `mix()`.

- [ ] **Step 1: Написать падающие тесты**

В `tests/audio/test_mixer.cpp` после `mixer positional attenuation is inverse distance` добавить:

```cpp
TEST_CASE("mixer positional attenuation uses the listener rolloff factor") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    Mixer::Listener listener;
    listener.rolloff = 2.0f;
    mixer.set_listener(listener);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 10.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
    CHECK(amplitude == doctest::Approx(1000.0f / 3.0f).epsilon(0.02));
}

TEST_CASE("mixer positional attenuation disables rolloff when factor is not positive") {
    for (float rolloff : {0.0f, -1.0f}) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        Mixer::Listener listener;
        listener.rolloff = rolloff;
        mixer.set_listener(listener);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 10.0f,
                                     5.0f, 100.0f);
        auto out = run(mixer, 1);
        const float amplitude =
            static_cast<float>(out[0]) + static_cast<float>(out[1]);
        CHECK(amplitude == doctest::Approx(1000.0f).epsilon(0.02));
    }
}
```

- [ ] **Step 2: Убедиться, что тесты падают**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build --target gl_audio_tests
```

Expected: FAIL компиляции — `Mixer::Listener` не имеет `rolloff` (или тест падает по амплитуде после компиляции, если поле уже добавлено).

- [ ] **Step 3: Добавить поле в `Listener`**

`src/audio/include/gl/audio/mixer.hpp`, struct `Listener` (после `top_z`):

```cpp
        float rolloff = 1.0f;
```

В private-секции после `listener_top_z_`:

```cpp
    std::atomic<float> listener_rolloff_{1.0f};
```

- [ ] **Step 4: Сохранять rolloff в `set_listener`**

`src/audio/src/mixer.cpp`, в `Mixer::set_listener(const Listener&)` после `listener_top_z_.store(...)`:

```cpp
    listener_rolloff_.store(listener.rolloff, std::memory_order_relaxed);
```

3-арг overload создаёт `Listener` с дефолтным `rolloff=1.0f` — менять не нужно.

- [ ] **Step 5: Применить формулу**

`src/audio/src/mixer.cpp`, в `Mixer::mix` после `master`:

```cpp
    const float listener_rolloff = listener_rolloff_.load(std::memory_order_relaxed);
```

В positional-ветке заменить блок `att`:

```cpp
                    float att = 0.0f;
                    if (voice.outer_radius > 0.0f && distance <= voice.outer_radius) {
                        if (distance <= min_distance || listener_rolloff <= 0.0f) {
                            att = 1.0f;
                        } else {
                            att = min_distance /
                                  (min_distance +
                                   listener_rolloff * (distance - min_distance));
                        }
                    }
```

- [ ] **Step 6: Прогнать focused-тесты**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe
```

Expected: все прежние кейсы + 2 новых зелёные (`Status: SUCCESS!`).

- [ ] **Step 7: Коммит**

```powershell
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp tests/audio/test_mixer.cpp
git commit -m "feat: model DS3D listener rolloff factor in positional audio"
```

---

### Task 4: B10 — group `+0x38` campaign sweep

**Files:**
- Modify: `tests/assets/test_audio_real.cpp`
- Modify: `docs/research/p8-p3-residuals.md`
- Modify: `docs/research/parity-matrix.md` (P8-8 caveat)

**Interfaces:**
- Consumes: `GameVfs::mount/list/read`, `parse_lvl`, `LvlEnvSound::d`.
- Produces: research-раздел B10 (`0/N` или список уровней с группами) и регрессионный real-тест.

- [ ] **Step 1: Добавить real-тест**

В конец `tests/assets/test_audio_real.cpp`:

```cpp
TEST_CASE("audio real: campaign levels do not use ambient groups" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    std::size_t level_count = 0;
    std::size_t levels_with_groups = 0;
    for (const VfsEntry& entry : vfs->list()) {
        if (entry.path.rfind("levels/lvl/", 0) != 0) continue;
        if (entry.path.size() < 4 ||
            entry.path.compare(entry.path.size() - 4, 4, ".lvl") != 0)
            continue;
        auto data = vfs->read(entry.path);
        REQUIRE_MESSAGE(data.has_value(), entry.path);
        auto lvl = parse_lvl(data.value());
        REQUIRE_MESSAGE(lvl.has_value(), entry.path);
        ++level_count;
        for (const LvlEnvSound& sound : lvl->environment.sounds) {
            if (sound.d != 0) {
                MESSAGE(entry.path << " group=" << sound.d);
                ++levels_with_groups;
                break;
            }
        }
    }
    MESSAGE("levels=" << level_count << " with_groups=" << levels_with_groups);
    CHECK(level_count == 175);
    CHECK(levels_with_groups == 0);
}
```

- [ ] **Step 2: Собрать и прогнать real-тест**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build --target gl_assets_real_tests
build\bin\gl_assets_real_tests.exe --test-case="*ambient groups*" --success
```

Expected Outcome A: `levels=175 with_groups=0`, тест PASS.

- [ ] **Step 3: Обработать Outcome B (если `with_groups>0`)**

Если тест напечатал уровни с группами — **не коммитить падающее утверждение**. Заменить финальные `CHECK` на регрессию фактического множества и завести follow-up:

```cpp
    CHECK(level_count == 175);
    CHECK(levels_with_groups == <фактическое число>);
```

В `docs/research/p8-p3-residuals.md` раздел B10: перечислить levels/group counts и открыть задачу `P8-B10b` (group scheduler: один участник/проход + 60000 ms) в `docs/STATUS.md` Open Questions. Код `Ambience` не менять.

- [ ] **Step 4: Дописать research B10 (Outcome A)**

```markdown
## B10 — group `+0x38` data sweep

- Тест: `tests/assets/test_audio_real.cpp` — `audio real: campaign levels do not
  use ambient groups`; `GameVfs` + `parse_lvl` по всем `levels/lvl/*.lvl`.
- Результат: `levels=175 with_groups=0` (дата, вывод).
- Outcome: **A — группы не используются в кампании**; B10 закрыт inert;
  `Ambience` не моделирует `+0x38` — корректно для данных.
```

- [ ] **Step 5: Matrix P8-8**

Caveat `group +0x38 → P8-B10` заменить на `group +0x38 used on 2/175 levels (l12_1, l1_2; group=1, B10)`; моделирование — `P8-B10b`.

- [ ] **Step 6: Коммит**

```powershell
$p='docs\research\p8-p3-residuals.md'; $b=[IO.File]::ReadAllBytes($p); "nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
git add tests/assets/test_audio_real.cpp docs/research/p8-p3-residuals.md docs/research/parity-matrix.md
git commit -m "test: sweep campaign levels for ambient groups (P8-B10)"
```

---

### Task 5: B11 — `gv_sound_speak_vol`

**Files:**
- Modify: `docs/research/p8-p3-residuals.md`
- Modify: `tools/glgame/main.cpp` (только Outcome A)
- Modify: `docs/research/parity-matrix.md` (P8-2/P8-4)

**Interfaces:**
- Consumes: `Config::get_int`, `Mixer::play(clip, gain)`, `play_sound_effect`.
- Produces: `App::speak_volume_` (`float`) и gain диалогового голоса; research-раздел B11.

- [ ] **Step 1: Дизасм диалогового пути**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120a12b5 --stop-address=0x120a1360 "I:\Games\Златогорье-2\Client.dll" 2>$null
& $od -d --x86-asm-syntax=intel --no-show-raw-insn "I:\Games\Златогорье-2\Client.dll" 2>$null | Select-String -Pattern "12106b04"
```

Expected: `0x120a12ed mov edx,[0x12106b04]` (speak_vol handle) и `0x120a1320 push dword ptr [edx + 0x8c]` (значение speak_vol как volume play-wrapper `0x120bf928`); `0x120a1338 push 0x64` — громкость `ChannelSetAttributes` фиксирована 100.

- [ ] **Step 2: Записать research B11**

```markdown
## B11 — gv_sound_speak_vol

- Регистратор `0x120029A7–0x12002A0E`: `gv_sound_speak_vol` (`0x12122AC0`,
  default 100) → global `0x12106B04`.
- Dialog path `0x120A12B5..0x120A1353`: `0x120a12ed mov edx,[0x12106b04]`;
  `0x120a1320 push [edx+0x8c]` → volume аргумент `DARE` play-wrapper
  `0x120bf928`; channel attributes `0x120a1338 push 0x64` (fixed 100).
- Outcome: **A — speak_vol масштабирует диалоговую озвучку** (percent 0..100);
  порт должен передавать `speak_vol/100` как gain клипа.
```

Если evidence не подтверждает — Outcome B/C: записать проверенное, код не менять, пропустить Steps 3–5.

- [ ] **Step 3: Прочитать `speak_vol` в `init_audio`**

`tools/glgame/main.cpp`, после `const int effect_vol = ...` (≈строка 1001):

```cpp
        const int speak_vol = config_.get_int("gv_sound_speak_vol").value_or(100);
        speak_volume_ = std::clamp(speak_vol, 0, 100) / 100.0f;
```

В private-членах рядом с `soundscape_` (≈строка 4121):

```cpp
    float speak_volume_ = 1.0f;
```

- [ ] **Step 4: Применить gain к диалоговому голосу**

В `play_sound_effect` (≈строка 1031):

```cpp
        if (auto clip = sound_bank_->get(name))
            mixer_->play(std::move(clip), speak_volume_);
```

`--master-volume` остаётся в `Mixer` и не дублируется.

- [ ] **Step 5: Собрать и прогнать focused-тесты**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build --target glgame gl_audio_tests gl_script_tests
build\bin\gl_audio_tests.exe
build\bin\gl_script_tests.exe --test-case="*registry*,*dialog*" --success
```

Expected: зелёные; `glgame.exe --help` без изменений.

- [ ] **Step 6: Matrix P8-2/P8-4**

P8-2 caveat `speak_vol → P8-B11` заменить на `speak_vol applied to dialog gain (B11)`. P8-4 caveat `speak_vol не читается → P8-B11` заменить на `speak_vol reads/applied`.

- [ ] **Step 7: Коммит**

```powershell
$p='docs\research\p8-p3-residuals.md'; $b=[IO.File]::ReadAllBytes($p); "nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
git add tools/glgame/main.cpp docs/research/p8-p3-residuals.md docs/research/parity-matrix.md
git commit -m "feat: apply gv_sound_speak_vol to dialog voice (P8-B11)"
```

Если Outcome B/C — коммит только docs:

```powershell
git add docs/research/p8-p3-residuals.md docs/research/parity-matrix.md
git commit -m "docs: record P8-B11 speak_vol evidence"
```

---

### Task 6: B15 — `timer_other` → `path_ptr`

**Files:**
- Modify: `tools/live/gl_live_capture.cpp`
- Modify: `tools/live/README.md`
- Modify: `docs/research/p8c-positional-audio.md`

**Interfaces:**
- Consumes: `AudioRecord`, `write_audio_capture`.
- Produces: поле `path_ptr` и выходной токен `path_ptr`; поведение неизменно.

- [ ] **Step 1: Переименовать поле**

`tools/live/gl_live_capture.cpp`:

```cpp
    uint32_t path_ptr = 0;
```

Заменить чтение `r.timer_other` → `r.path_ptr` (≈1532) и запись в `sound=` (≈1578):

```cpp
        out << "sound=" << r.id << "|" << r.timer << "|" << r.path_ptr << "|" << r.x
```

- [ ] **Step 2: Обновить README**

`tools/live/README.md` строка формата (≈162):

```markdown
  and one `sound=id|path_ptr|x|y|z|radius|vol_a|vol_b|min|max|a|b|c|d`
```

и добавить пояснение: `path_ptr` — heap-указатель буфера пути (`+0x08`), не таймер.

- [ ] **Step 3: Обновить `p8c` research**

`docs/research/p8c-positional-audio.md` строки ≈431–432:

```markdown
| +0x04 | u32 | timer/next ms (not SENV) |
| +0x08 | u32 | heap path pointer (not a timer; P8-B15) |
```

- [ ] **Step 4: Пересобрать i686 tool**

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/gl_live_capture.cpp `
    -o tools/live/gl_live_capture.exe -lpsapi -lshell32
```

Expected: exit 0; `tools/live/gl_live_capture.exe --help` работает. exe gitignored — не коммитить.

- [ ] **Step 5: Коммит**

```powershell
$p='tools\live\README.md'; $b=[IO.File]::ReadAllBytes($p); "nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
git add tools/live/gl_live_capture.cpp tools/live/README.md docs/research/p8c-positional-audio.md
git commit -m "refactor: rename audio capture timer_other to path_ptr (P8-B15)"
```

---

### Task 7: Closure — DECISIONS/STATUS/PROJECT/matrix + full ctest

**Files:**
- Modify: `docs/DECISIONS.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (backlog rows)

**Interfaces:**
- Consumes: результаты Tasks 1–6.
- Produces: закрытые P8-B4/B6/B8/B10/B11/B15, обновлённые доки, зелёный полный ctest.

- [ ] **Step 1: Добавить DECISIONS**

В конец `docs/DECISIONS.md`:

```markdown
| D-134 | 2026-12-12 | P8-B8 general rolloff: `Mixer::Listener` carries `rolloff` (default `1.0f`), positional gain uses the DS3D formula `min/(min+rolloff*(d-min))`, `d<=min` or `rolloff<=0` → `1`, gate `d<=outer` unchanged. Original sends `Set3DFactors(-1,1,1)` so rolloff is `1` in-game; the port remains identical at `1` and the formula is covered by a rolloff=2 test. P8-B8 closed. | Matches the extracted `dsound.dll` distance function (`FUN_510a5ec0`, P8d research); removes the `min/d`-only deviation. |
| D-135 | 2026-12-12 | P8-B11 speak volume: the Client dialog path loads `gv_sound_speak_vol` (`0x12106B04`) and pushes `[handle+0x8c]` as the DARE play volume; the port reads it (default 100) and passes `clamp(0..100)/100` as the dialog clip gain. Master volume stays global. P8-B11 closed (Outcome A). | Static evidence `0x120a12ed`/`0x120a1320`; parity with the original dialog loudness. |
| D-136 | 2026-12-12 | P8 P3 residuals: B4 MusicHandleEvents is called from the Client WndProc `0x120C99D8` on window message `0x8001` (`0x120C13F4` → thunk `0x120D250C` → IAT `0x120F501C`; sender of `0x8001` unverified), B6 named the DARE extra args (`SamplePlay3DEx` args 2-6 used (a2/a3/a4 DS3D roles unverified), volume=a7, loop=a8, `StreamPlay` arg4=volume), B10 campaign sweep found group `+0x38` used on 2/175 levels (`l12_1`, `l1_2`; `group=1`), B15 renamed the capture `timer_other` field to `path_ptr`. P8-B4/B6/B15 closed; P8-B10 partial with follow-up P8-B10b (group scheduler); no port behavior change beyond docs/tool naming. | Evidence in `docs/research/p8-p3-residuals.md`; records the real B10 Outcome B instead of speculative scheduler work. |
```

- [ ] **Step 2: Обновить STATUS**

В начало `docs/STATUS.md` добавить секцию `## P8 P3 residuals (completed 2026-12-12)` с: задачами, outcome каждого пункта, тестами (focused + full ctest с реальным временем), residual/minors, manual gates open (B8/B11). Обновить чек-лист backlog: P8-B4/B6/B8/B11/B15 → `done`; P8-B10 → `partial` (Outcome B, follow-up `P8-B10b`).

- [ ] **Step 3: Обновить PROJECT**

В строке P8 (таблица подпроектов) дописать: `P8 P3 residuals 2026-12-12: B4/B6/B8/B11/B15 closed; B10 partial (2/175 levels use groups, P8-B10b); D-134/D-135/D-136`.

- [ ] **Step 4: Обновить matrix**

В `docs/research/parity-matrix.md`:
- P8-10: extras named (B6).
- P8-13: убрать B8/B11 из caveat (closed); B10 → `partial` (groups on 2/175, `P8-B10b`).
- P8-2/P8-4/P8-7/P8-8 — как в Tasks 1/4/5.

- [ ] **Step 5: Обновить audit backlog**

`docs/research/parity-audit-p8-2026-12-10.md`: строки backlog B4/B6/B8/B11/B15 пометить `closed 2026-12-12 (см. p8-p3-residuals.md)`; B10 → `partial, follow-up P8-B10b`. Не переписывать исторические статусы сверх пометки.

- [ ] **Step 6: Собрать всё**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build
```

Expected: exit 0 (закрыть `glgame.exe`, если запущен).

- [ ] **Step 7: Полный ctest**

```powershell
ctest --test-dir build --output-on-failure
```

Expected: все тесты зелёные (было 23; с новым real-кейсом — 24, если он регистрируется отдельным executable; внутри `gl_assets_real_tests` число кейсов растёт). Записать реальное число/время в STATUS.

- [ ] **Step 8: Проверить кодировку всех правленых доков**

```powershell
foreach ($p in 'docs\DECISIONS.md','docs\STATUS.md','docs\PROJECT.md','docs\research\parity-matrix.md','docs\research\p8-p3-residuals.md') {
  $b=[IO.File]::ReadAllBytes($p)
  "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
```

Expected: `nul=0 bom=False` для каждого.

- [ ] **Step 9: Коммит closure**

```powershell
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md docs/research/parity-matrix.md docs/research/parity-audit-p8-2026-12-10.md
git commit -m "docs: close P8 P3 residuals (B4/B6/B8/B10/B11/B15)"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** B4 → Task 1; B6 → Task 2; B8 → Task 3; B10 → Task 4; B11 → Task 5; B15 → Task 6; docs/DECISIONS/ctest → Task 7. Все пункты спеки покрыты.
- **Placeholders:** нет `TBD/TODO`; research-шаги содержат точные команды и expected, code-шаги — полный код.
- **Type consistency:** `Listener::rolloff` (float), `listener_rolloff_` (atomic float), `speak_volume_` (float), `AudioRecord::path_ptr` (uint32_t) согласованы между задачами.
- **Conditional outcomes:** B4/B6/B10/B11 содержат явные ветки A/B/C; при B/C код не меняется и evidence фиксируется.
