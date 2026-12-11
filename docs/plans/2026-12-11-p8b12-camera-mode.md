# P8-B12 Dynamic Camera Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Match the original listener for camera mode 2 (live `l1_1`: z=30, front `(0,0,−1)`, top `(0,−1,0)`) and support dynamic mode selection if the original changes it.

**Architecture:** Research finds the writer/trigger of `manager+0x34`. `Mixer` gains a generic `Listener` (position + front/top) and computes pan in the listener basis; existing mode 0/1 overloads stay. `Ambience`/`glgame` pass the resolved listener; `--camera-mode` overrides auto for tests.

**Tech Stack:** C++20, CMake+Ninja, doctest, SDL2 (tools), Ghidra/llvm-objdump, 32-bit live capture.

**Spec:** `docs/specs/2026-12-11-p8b12-camera-mode-design.md`

## Global Constraints

- C++20; `audio` SDL-free; no new dependencies.
- Production default must match the original: mode 2 if no dynamic trigger is proven.
- Existing mode 0/1 API/tests remain supported via the old `set_listener(x,y[,z])` overloads.
- Research evidence: file/SHA/ImageBase/VA/RVA/tool or live key; no guessing; unavailable → `unverified` + fallback, recorded.
- Manual audible gate is the user's; no agent pass.
- Docs UTF-8 no BOM/NUL; commits authorized per task.

---

### Task 1: Research — writer/trigger of `manager+0x34` and `+0x40`

**Files:**
- Create: `docs/research/p8b12-camera-mode.md`

**Interfaces:**
- Consumes: `Client.dll`, `GoldenLand.exe`, live `GoldenLand.exe`, `tools/live/gl_live_capture --audio-scan`.
- Produces: resolved mode/trigger (or documented absence) used by Task 3.

- [x] **Step 1: Static Client writes**

```powershell
$d=".local\decomp\client\decompiled.c"
Select-String -Path $d -Pattern '\+ 0x34\) =|\+ 0x40\) =|\[.*\+ 0x34\] =|\[.*\+ 0x40\] =' |
  ForEach-Object { $_.LineNumber.ToString()+": "+$_.Line.Trim() }
```

Record every write whose base is the audio manager (`DAT_12110f14`/`FUN_120be6c4` object). Confirm the constructor default `+0x34=2` and `+0x40=30.0f`. If a writer exists, map its function/call site and the condition (camera state/message). Use `llvm-objdump` to confirm register/stack arguments; decompiler alone is not enough.

- [x] **Step 2: Static host writes**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -p 'I:\Games\Златогорье-2\GoldenLand.exe' | Select-String -Pattern 'ImageBase|GetClientAPI|Client.dll'
```

Import `GoldenLand.exe` into Ghidra (same headless workflow as `docs/plans/2026-12-10-p8d-ds3d-distance-pan.md` Task 1), find `GetClientAPI`/manager-pointer uses, and search for writes to manager `+0x34`/`+0x40`. Record RVAs and conditions. If the host writer cannot be isolated, record that and rely on live.

- [x] **Step 3: Live sampling at different camera states**

Reuse the 32-bit `--audio-scan` (no tool change):

```powershell
.\tools\live\gl_live_capture.exe --audio-scan --pid <PID> --out "$env:TEMP\audio-mode-a.txt" --timeout 60
# user moves/zooms the camera or changes view
.\tools\live\gl_live_capture.exe --audio-scan --pid <PID> --out "$env:TEMP\audio-mode-b.txt" --timeout 60
```

Repeat at least three distinct camera states. Record `camera_mode`, `listener_pos`, `listener_front/top`, and `+0x40` (listener z for mode 2). If mode stays 2 and z stays 30, record “constant mode 2” as the result. If it changes, record the trigger/values.

- [x] **Step 4: Write research doc and gate**

Write `docs/research/p8b12-camera-mode.md` with hashes, static/live evidence, the trigger (or documented absence), and `+0x40` behavior. If neither static nor live yields a trigger, state explicitly that mode 2 is the proven default and dynamic switching is unverified; Task 3 must use mode 2.

- [x] **Step 5: Commit**

```powershell
$p="docs/research/p8b12-camera-mode.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: research P8-B12 camera mode writer"
```

---

### Task 2: Mixer generic Listener

**Files:**
- Modify: `src/audio/include/gl/audio/mixer.hpp`
- Modify: `src/audio/src/mixer.cpp`
- Test: `tests/audio/test_mixer.cpp`

**Interfaces:**
- Produces: `struct Mixer::Listener`, `void set_listener(const Listener&)`; mode 0/1 overloads kept; Task 3 uses the Listener.

- [x] **Step 1: Write failing mode-2 listener tests**

Append to `tests/audio/test_mixer.cpp`:

```cpp
TEST_CASE("mixer mode 2 listener uses top-down distance and pan") {
    struct Case {
        float sx, sy, sz;
        float gain;
        bool pan_right;
    };
    const Case cases[] = {
        {0.0f, 0.0f, 0.0f, 136.67f, false},
        {5.0f, 0.0f, 0.0f, 134.81f, true},
        {0.0f, 5.0f, 0.0f, 134.81f, false},
    };
    for (const Case& c : cases) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        Mixer::Listener listener;
        listener.x = 0.0f;
        listener.y = 0.0f;
        listener.z = 30.0f;
        listener.front_x = 0.0f;
        listener.front_y = 0.0f;
        listener.front_z = -1.0f;
        listener.top_x = 0.0f;
        listener.top_y = -1.0f;
        listener.top_z = 0.0f;
        mixer.set_listener(listener);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), c.sx, c.sy, 4.1f,
                                     100.0f, 1.0f, c.sz);
        auto out = run(mixer, 1);
        const float sum = static_cast<float>(out[0]) + static_cast<float>(out[1]);
        CHECK(sum == doctest::Approx(c.gain).epsilon(0.02));
        if (c.pan_right) CHECK(out[1] > out[0]);
        else CHECK(out[1] == doctest::Approx(out[0]).epsilon(0.02));
    }
}

TEST_CASE("mixer mode 2 near-field uses x/z radius") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    Mixer::Listener listener;
    listener.z = 30.0f;
    listener.front_z = -1.0f;
    listener.front_y = 0.0f;
    listener.top_y = -1.0f;
    listener.top_z = 0.0f;
    mixer.set_listener(listener);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 0.0f, 4.1f,
                                 100.0f, 1.0f, 29.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == doctest::Approx(500.0f).epsilon(0.02));
    CHECK(out[1] == doctest::Approx(500.0f).epsilon(0.02));
}
```

- [x] **Step 2: Run to verify failures**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*mode 2*"
```

Expected: compile error (`Mixer::Listener`/`set_listener(Listener)` missing).

- [x] **Step 3: Add the Listener API and atomics**

In `src/audio/include/gl/audio/mixer.hpp`, add before the class or inside public:

```cpp
    struct Listener {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float front_x = 0.0f, front_y = -1.0f, front_z = 0.0f;
        float top_x = 0.0f, top_y = 0.0f, top_z = 1.0f;
    };
```

and:

```cpp
    void set_listener(const Listener& listener);
```

Add atomics next to the existing listener atomics:

```cpp
    std::atomic<float> listener_front_x_{0.0f};
    std::atomic<float> listener_front_y_{-1.0f};
    std::atomic<float> listener_front_z_{0.0f};
    std::atomic<float> listener_top_x_{0.0f};
    std::atomic<float> listener_top_y_{0.0f};
    std::atomic<float> listener_top_z_{1.0f};
```

- [x] **Step 4: Implement the generic listener and pan basis**

In `src/audio/src/mixer.cpp` replace the 3-arg setter with:

```cpp
void Mixer::set_listener(float world_x, float world_y, float world_z) {
    Listener listener;
    listener.x = world_x;
    listener.y = world_y;
    listener.z = world_z;
    set_listener(listener);
}

void Mixer::set_listener(const Listener& listener) {
    listener_x_.store(listener.x, std::memory_order_relaxed);
    listener_y_.store(listener.y, std::memory_order_relaxed);
    listener_z_.store(listener.z, std::memory_order_relaxed);
    listener_front_x_.store(listener.front_x, std::memory_order_relaxed);
    listener_front_y_.store(listener.front_y, std::memory_order_relaxed);
    listener_front_z_.store(listener.front_z, std::memory_order_relaxed);
    listener_top_x_.store(listener.top_x, std::memory_order_relaxed);
    listener_top_y_.store(listener.top_y, std::memory_order_relaxed);
    listener_top_z_.store(listener.top_z, std::memory_order_relaxed);
}
```

In `mix`, after loading listener x/y/z, load front/top and compute the basis:

```cpp
    const float front_x = listener_front_x_.load(std::memory_order_relaxed);
    const float front_y = listener_front_y_.load(std::memory_order_relaxed);
    const float front_z = listener_front_z_.load(std::memory_order_relaxed);
    const float top_x = listener_top_x_.load(std::memory_order_relaxed);
    const float top_y = listener_top_y_.load(std::memory_order_relaxed);
    const float top_z = listener_top_z_.load(std::memory_order_relaxed);
    float right_x = top_y * front_z - top_z * front_y;
    float right_y = top_z * front_x - top_x * front_z;
    float right_z = top_x * front_y - top_y * front_x;
    const float right_len = std::sqrt(right_x * right_x + right_y * right_y + right_z * right_z);
    if (right_len > 1e-6f) {
        right_x /= right_len;
        right_y /= right_len;
        right_z /= right_len;
    } else {
        right_x = 1.0f;
        right_y = 0.0f;
        right_z = 0.0f;
    }
```

Replace `x_ms`/`z_ms`:

```cpp
                    const float x_ms = dx * right_x + dy * right_y + dz * right_z;
                    const float z_ms = dx * front_x + dy * front_y + dz * front_z;
```

Everything else (distance, gate, tangent pan, near-field) stays unchanged.

- [x] **Step 5: Run tests**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*mode 2*"
build\bin\gl_audio_tests.exe --test-case="*positional*"
build\bin\gl_audio_tests.exe
```

Expected: mode-2 tests pass; all existing positional/mode0-1 tests pass (old `set_listener` uses mode0/1 defaults).

- [x] **Step 6: Commit**

```bash
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp tests/audio/test_mixer.cpp
git commit -m "feat: add generic listener basis to positional mixer"
```

---

### Task 3: Ambience/glgame camera mode selection

**Files:**
- Modify: `src/audio/include/gl/audio/ambience.hpp`
- Modify: `src/audio/src/ambience.cpp`
- Modify: `tools/glgame/main.cpp`
- Test: `tests/audio/test_ambience.cpp`

**Interfaces:**
- Consumes: `Mixer::Listener`; research trigger from Task 1.
- Produces: production listener (mode 2 default/trigger) and `--camera-mode`.

- [x] **Step 1: Write failing ambience listener test**

Append to `tests/audio/test_ambience.cpp`:

```cpp
TEST_CASE("ambience accepts an explicit mode 2 listener") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 4.1f, 1.0f, 100, 0x80)});
    Mixer::Listener listener;
    listener.z = 30.0f;
    listener.front_z = -1.0f;
    listener.front_y = 0.0f;
    listener.top_y = -1.0f;
    listener.top_z = 0.0f;
    ambience.update(listener, true, 1000);
    ambience.update(listener, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(136.7f).epsilon(0.02));
}
```

- [x] **Step 2: Run to verify failure**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*explicit mode 2*"
```

Expected: compile error (no Listener overload).

- [x] **Step 3: Add the Ambience overload**

In `ambience.hpp` add:

```cpp
    void update(const Mixer::Listener& listener, bool day, std::uint64_t now_ms);
```

In `ambience.cpp`, rename the current 5-arg implementation to the listener overload and make wrappers:

```cpp
void Ambience::update(float listener_x, float listener_y, bool day, std::uint64_t now_ms) {
    update(listener_x, listener_y, 0.0f, day, now_ms);
}

void Ambience::update(float listener_x, float listener_y, float listener_z, bool day,
                      std::uint64_t now_ms) {
    Mixer::Listener listener;
    listener.x = listener_x;
    listener.y = listener_y;
    listener.z = listener_z;
    update(listener, day, now_ms);
}

void Ambience::update(const Mixer::Listener& listener, bool day, std::uint64_t now_ms) {
    mixer_.set_listener(listener);
```

Keep the rest of the body unchanged (scheduler/gate/mute/collect).

- [x] **Step 4: Add camera mode resolution and CLI**

In `tools/glgame/main.cpp`:

Add to `struct Options`:

```cpp
    int camera_mode = -1;
```

Add help:

```
  --camera-mode <0|1|2>  Override the audio listener camera mode (default auto)
```

Add parsing near `--camera-x`:

```cpp
} else if (arg == "--camera-mode") {
    if (!next_value(arg, value) || !parse_int(value, options.camera_mode) ||
        options.camera_mode < 0 || options.camera_mode > 2) {
        std::fprintf(stderr, "glgame: invalid --camera-mode: %.*s\n",
                     static_cast<int>(value.size()), value.data());
        return ParseStatus::error;
    }
```

Add helpers near the other free functions:

```cpp
int camera_listener_mode(const gl::render::Camera& camera) {
    (void)camera;
    return 2;
}

gl::audio::Mixer::Listener camera_listener(float x, float y, int mode) {
    gl::audio::Mixer::Listener listener;
    listener.x = x;
    listener.y = y;
    if (mode == 2) {
        listener.z = 30.0f;
        listener.front_x = 0.0f;
        listener.front_y = 0.0f;
        listener.front_z = -1.0f;
        listener.top_x = 0.0f;
        listener.top_y = -1.0f;
        listener.top_z = 0.0f;
    } else {
        listener.z = 1.5f;
        listener.front_x = 0.0f;
        listener.front_y = -1.0f;
        listener.front_z = 0.0f;
        listener.top_x = 0.0f;
        listener.top_y = 0.0f;
        listener.top_z = 1.0f;
    }
    return listener;
}
```

If Task 1 found a trigger, replace the `camera_listener_mode` body with that mapping; the research doc is the reference.

Replace the ambience update call:

```cpp
                const int mode = options_.camera_mode >= 0
                                     ? options_.camera_mode
                                     : camera_listener_mode(level_->camera());
                const auto listener = camera_listener(center.x, center.y, mode);
                ambience_->update(listener,
                                  gl::game::day_night_factor(calendar_.now()) >= 0.5, now);
```

- [x] **Step 5: Run focused tests/build**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*ambience*"
build\bin\gl_audio_tests.exe
cmake --build build
build\bin\glgame.exe --help
```

Expected: explicit mode-2 ambience test passes; all audio tests pass; build OK; help lists `--camera-mode`.

- [x] **Step 6: Commit**

```bash
git add src/audio/include/gl/audio/ambience.hpp src/audio/src/ambience.cpp \
  tools/glgame/main.cpp tests/audio/test_ambience.cpp
git commit -m "feat: drive positional audio listener from camera mode"
```

---

### Task 4: Decision, docs, full verification

**Files:**
- Modify: `docs/DECISIONS.md` (append D-125)
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-11-p8b12-camera-mode.md` (checkboxes)

- [x] **Step 1: Append D-125**

```markdown
| D-125 | 2026-12-11 | P8-B12 camera mode / listener: the original `Client.dll` manager `+0x34` selects the 3D listener; live `l1_1` (2026-12-10) is mode 2 (`+0x40=30`, front `(0,0,-1)`, top `(0,-1,0)`) while the port hardcoded mode 0/1 (`z=1.5`). Port adds a generic `Mixer::Listener` (position + front/top), computes the right basis `top×front`, and passes the camera listener from `glgame`; mode 0/1 overloads remain for compatibility/tests. Research `docs/research/p8b12-camera-mode.md` determines the writer/trigger or documents constant mode 2; if no trigger is proven, mode 2 is the default. `--camera-mode 0|1|2` overrides auto for tests. Non-goals: EAX/reverb (P8-B7), `+0x2C` runtime mutation (P8-B14), camera/zoom logic. | Fixes the P8-audit P1 mismatch (wrong listener z/orientation/pan on the real level); generic basis is cheap and avoids future camera-mode rewrites. Spec `docs/specs/2026-12-11-p8b12-camera-mode-design.md`. |
```

- [x] **Step 2: Full ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: 23/23 passed, 0 failed; record count/time. Close `glgame.exe` if linking fails.

- [x] **Step 3: Update STATUS/PROJECT and tick plan**

Replace the `Current task (2026-12-11) — P8-B12` block with a completed section
(research result, mode default/trigger, test output, manual gate open).
Append the P8-B12 result to the P8 row in `docs/PROJECT.md` and update the P8
audit backlog entry P8-B12 to done/partial per the research result.

- [x] **Step 4: Verify encoding/checkboxes**

```powershell
$files=@('docs/research/p8b12-camera-mode.md',
         'docs/specs/2026-12-11-p8b12-camera-mode-design.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-11-p8b12-camera-mode.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b12-camera-mode.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 5: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/specs/2026-12-11-p8b12-camera-mode-design.md \
  docs/plans/2026-12-11-p8b12-camera-mode.md
git commit -m "docs: record P8-B12 camera mode implementation"
```

---

## Self-Review

- Spec §1–3 → Tasks 1–3.
- Spec §4 research gates → Task 1 (static Client, host, live; STOP/fallback rule).
- Spec §5 generic Listener/basis → Task 2; Ambience/glgame/CLI → Task 3.
- Spec §6 tests → Tasks 2–3, full ctest Task 4; §7 acceptance → Task 4.
- Spec §8 risks (host writer unavailable, z on other views, top-down pan) → Task 1 doc
  and STATUS residual.
- Types are identical across tasks: `Mixer::Listener`,
  `set_listener(const Listener&)`,
  `Ambience::update(const Mixer::Listener&, bool, std::uint64_t)`.
- If Task 1 finds a proven trigger, Task 3's `camera_listener_mode` is filled from that
  evidence; if not, it returns mode 2 (the live/default behavior), which is the
  approved fallback.
