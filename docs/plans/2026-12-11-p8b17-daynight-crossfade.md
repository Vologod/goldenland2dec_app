# P8-B17 Day/Night Crossfade Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Match the original day/night ambience: two loop samples with continuous `f`/`1-f` gains, 1000 ms start/stop fades, no 0.5 snap; music stays a stream.

**Architecture:** `Soundscape` gains a `ClipProvider`, loads day/night `AudioClip`s, and drives two `Mixer` sample voices with per-frame gains. `glgame` passes the raw `day_night_factor`. Docs D-132 close P8-B17/B3.

**Tech Stack:** C++20, doctest, CMake+Ninja, existing Mixer/AudioClip.

**Spec:** `docs/specs/2026-12-11-p8b17-daynight-crossfade-design.md`

## Global Constraints

- C++20; `audio` SDL-free; no new deps; no comments.
- Music remains a stream; day/night become decoded loop clips.
- No 0.5 threshold; continuous `f`/`1-f`; 1000 ms start/stop fades.
- Parser/formats untouched; manual gate user.
- Docs UTF-8 no BOM/NUL; commits authorized per task.

---

### Task 1: Soundscape dual-clip crossfade

**Files:**
- Modify: `src/audio/include/gl/audio/soundscape.hpp`
- Modify: `src/audio/src/soundscape.cpp`
- Test: `tests/audio/test_soundscape.cpp`

**Interfaces:**
- Consumes: `Mixer::play(clip,gain,loop)`, `Mixer::set_gain(handle,gain,fade)`, `Mixer::is_active`, `AudioClip`.
- Produces: `ClipProvider`, `apply(env,float factor)`, `set_day_night(float)`, dual ambient voice management.

- [x] **Step 1: Add the failing crossfade test**

Replace the ambient parts of `tests/audio/test_soundscape.cpp` with clip-based tests. Add helpers:

```cpp
std::shared_ptr<const gl::assets::AudioClip> make_clip(std::int16_t value) {
    auto clip = std::make_shared<gl::assets::AudioClip>();
    clip->sample_rate = 22050;
    clip->channels = 1;
    clip->samples.assign(4096, value);
    return clip;
}

ClipProvider make_clips() {
    return [](std::string_view name) -> std::shared_ptr<const gl::assets::AudioClip> {
        if (name == "sounds/ambience/day.wav") return make_clip(1000);
        if (name == "sounds/ambience/night.wav") return make_clip(2000);
        return nullptr;
    };
}
```

Add:

```cpp
TEST_CASE("soundscape crossfades day and night clips continuously") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 0.25f);
    auto out = run(mixer, 30000);
    const std::int16_t last = out[out.size() - 2];
    CHECK(last == doctest::Approx(1750).epsilon(0.02)); // 1000*0.25 + 2000*0.75

    soundscape.set_day_night(0.75f);
    auto out2 = run(mixer, 30000);
    CHECK(out2[out2.size() - 2] == doctest::Approx(1250).epsilon(0.02));
}

TEST_CASE("soundscape stops the day clip at factor zero and restarts it") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 1.0f);
    run(mixer, 30000);
    soundscape.set_day_night(0.0f);
    auto out = run(mixer, 30000);
    CHECK(out[out.size() - 2] == doctest::Approx(2000).epsilon(0.02));
    soundscape.set_day_night(0.5f);
    auto out2 = run(mixer, 30000);
    CHECK(out2[out2.size() - 2] == doctest::Approx(1500).epsilon(0.02));
}
```

Keep/adapt the music-stream test (empty `env.day_ambient/night_ambient`) and the
volume/stop test. Tests must use `ClipProvider` clips, not ambient streams.

- [x] **Step 2: Run to verify failure**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*soundscape*"
```

Expected: compile failure (no `ClipProvider`/float overload) / wrong gains.

- [x] **Step 3: Extend the header**

In `src/audio/include/gl/audio/soundscape.hpp`:

```cpp
using ClipProvider =
    std::function<std::shared_ptr<const gl::assets::AudioClip>(std::string_view)>;
```

Add includes `gl/assets/audio_clip.hpp` and `<string_view>`. Constructor:

```cpp
Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory = {},
           ClipProvider clips = {});
void apply(const gl::assets::LvlEnvironment& env, float day_night_factor);
void set_day_night(float factor);
void set_day_night(bool day);
```

Fields:

```cpp
    ClipProvider clips_;
    std::shared_ptr<const gl::assets::AudioClip> day_clip_;
    std::shared_ptr<const gl::assets::AudioClip> night_clip_;
    Mixer::VoiceHandle day_handle_ = 0;
    Mixer::VoiceHandle night_handle_ = 0;
    float day_last_gain_ = -1.0f;
    float night_last_gain_ = -1.0f;
    bool day_pending_ = false;
    bool night_pending_ = false;
    bool day_fading_ = false;
    bool night_fading_ = false;
    float day_night_ = 1.0f;
```

Private:

```cpp
    void update_ambient(Mixer::VoiceHandle& handle,
                        const std::shared_ptr<const gl::assets::AudioClip>& clip,
                        float target, float& last_gain, bool& pending, bool& fading);
```

- [x] **Step 4: Implement the dual-clip crossfade**

In `src/audio/src/soundscape.cpp`:

```cpp
Soundscape::Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory,
                       ClipProvider clips)
    : mixer_(mixer), loader_(std::move(loader)),
      factory_(factory ? std::move(factory) : StreamFactory(open_stream)),
      clips_(std::move(clips)) {}
```

`apply`:

```cpp
void Soundscape::apply(const gl::assets::LvlEnvironment& env, float factor) {
    stop();
    music_name_ = env.music;
    day_name_ = env.day_ambient;
    night_name_ = env.night_ambient;
    has_env_ = true;
    day_night_ = std::clamp(factor, 0.0f, 1.0f);
    day_clip_ = clips_ && !day_name_.empty() ? clips_(day_name_) : nullptr;
    night_clip_ = clips_ && !night_name_.empty() ? clips_(night_name_) : nullptr;
    start_music();
    update();
}
```

`set_day_night`:

```cpp
void Soundscape::set_day_night(float factor) {
    day_night_ = std::clamp(factor, 0.0f, 1.0f);
}

void Soundscape::set_day_night(bool day) {
    set_day_night(day ? 1.0f : 0.0f);
}
```

`update_ambient`:

```cpp
void Soundscape::update_ambient(
    Mixer::VoiceHandle& handle,
    const std::shared_ptr<const gl::assets::AudioClip>& clip,
    float target, float& last_gain, bool& pending, bool& fading) {
    target = std::clamp(target, 0.0f, 1.0f);
    if (!clip) {
        if (handle != 0) {
            mixer_.stop(handle);
            handle = 0;
        }
        last_gain = -1.0f;
        pending = false;
        fading = false;
        return;
    }
    const bool active = handle != 0 && mixer_.is_active(handle);
    if (active) pending = false;
    if (target <= 0.0f) {
        if (active && !fading) {
            mixer_.set_gain(handle, 0.0f, 1000);
            fading = true;
            last_gain = 0.0f;
        } else if (!active && handle != 0) {
            if (pending) mixer_.stop(handle);
            handle = 0;
            pending = false;
            fading = false;
            last_gain = -1.0f;
        }
        return;
    }
    if (handle != 0 && !active) {
        if (pending) return;
        handle = 0;
        last_gain = -1.0f;
    }
    if (handle == 0) {
        handle = mixer_.play(clip, 0.0f, true);
        if (handle == 0) return;
        pending = true;
        fading = false;
        mixer_.set_gain(handle, target, 1000);
        last_gain = target;
        return;
    }
    if (fading || std::fabs(target - last_gain) > 1e-4f) {
        mixer_.set_gain(handle, target, 0.0f);
        last_gain = target;
        fading = false;
    }
}
```

`update`:

```cpp
void Soundscape::update() {
    update_ambient(day_handle_, day_clip_, ambient_vol_ * day_night_,
                   day_last_gain_, day_pending_, day_fading_);
    update_ambient(night_handle_, night_clip_, ambient_vol_ * (1.0f - day_night_),
                   night_last_gain_, night_pending_, night_fading_);
    mixer_.collect();
}
```

`set_ambient_volume` stores and calls `update()`; `stop()` stops music/day/night,
clears clips/handles/flags, `mixer_.collect()`. Remove `start_ambient`/
`ambient_handle_` stream path.

- [x] **Step 5: Run focused/full audio tests**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*soundscape*"
build\bin\gl_audio_tests.exe
```

Expected: all soundscape/audio tests pass; music stream unchanged.

- [x] **Step 6: Commit**

```bash
git add src/audio/include/gl/audio/soundscape.hpp src/audio/src/soundscape.cpp tests/audio/test_soundscape.cpp
git commit -m "feat: crossfade dual day/night ambient clips"
```

---

### Task 2: glgame raw factor, D-132, full verification

**Files:**
- Modify: `tools/glgame/main.cpp`
- Modify: `docs/DECISIONS.md`
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`
- Modify: `docs/research/parity-audit-p8-2026-12-10.md`, `docs/research/parity-matrix.md`
- Modify: `docs/plans/2026-12-11-p8b17-daynight-crossfade.md`

- [x] **Step 1: Wire the ClipProvider and raw factor**

At Soundscape construction:

```cpp
        soundscape_ = std::make_unique<gl::audio::Soundscape>(
            *mixer_,
            [this](std::string_view p) -> gl::Result<gl::assets::Bytes> { return vfs_.read(p); },
            gl::audio::StreamFactory{},
            [this](std::string_view n) {
                return sound_bank_ ? sound_bank_->get(n) : nullptr;
            });
```

`apply_level_audio`:

```cpp
        soundscape_->apply(level_->level().environment,
                           gl::game::day_night_factor(calendar_.now()));
```

Per-frame:

```cpp
            soundscape_->set_day_night(gl::game::day_night_factor(calendar_.now()));
```

No `>=0.5` remains.

- [x] **Step 2: Append D-132**

```markdown
| D-132 | 2026-12-11 | P8-B17 day/night ambience: match the original with two decoded loop clips (DARE samples) driven by the continuous `day_night_factor`: day gain `ambient_vol*f`, night `ambient_vol*(1-f)` each frame, no 0.5 snap; start/stop fades 1000 ms; music remains a stream. `Soundscape` takes a `ClipProvider` (glgame passes `SoundBank`), and `glgame` passes the raw factor. P8-B17 and P8-B3 closed; parser/formats unchanged. | Restores continuous day/night crossfade and dual loops per the extracted Client policy. Spec `docs/specs/2026-12-11-p8b17-daynight-crossfade-design.md`. |
```

- [x] **Step 3: Full ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected 23/23 passed, 0 failed; record time.

- [x] **Step 4: Update STATUS/PROJECT/audit/matrix**

- B17/B3 done; P8-7 port becomes equivalent; recompute P8-13 counts from
  rows (likely 8 full/3 partial/1 gap — verify against the per-row table).
- Update counts consistently; remove B17/B3 from open gaps.
- STATUS completed section with real test/ctest numbers, manual gate open.
- PROJECT P8 row; D-132.
- Tick the plan.

- [x] **Step 5: Verify encoding/checkboxes and commit**

```powershell
$files=@('docs/DECISIONS.md','docs/STATUS.md','docs/PROJECT.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/specs/2026-12-11-p8b17-daynight-crossfade-design.md',
         'docs/plans/2026-12-11-p8b17-daynight-crossfade.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b17-daynight-crossfade.md -Pattern '^- \[ \]').Count
```

Expected `nul=0`, `bom=False`, unticked `0`.

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/parity-audit-p8-2026-12-10.md docs/research/parity-matrix.md \
  docs/specs/2026-12-11-p8b17-daynight-crossfade-design.md \
  docs/plans/2026-12-11-p8b17-daynight-crossfade.md
git commit -m "docs: record P8-B17 day/night crossfade"
```

---

## Self-Review

- Spec §3–4 (dual clips, ClipProvider, continuous gains, 1000 ms) → Task 1.
- Spec §4 glgame raw factor → Task 2 Step 1.
- Spec §5 tests → Task 1, full ctest Task 2.
- Spec §6–7 (D-132, B17/B3 close, counts) → Task 2.
- Music remains stream; parser untouched; no 0.5 threshold.
- Async start uses `pending` guard to avoid duplicate voices.
