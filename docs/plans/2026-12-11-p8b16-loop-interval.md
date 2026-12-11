# P8-B16 Loop Interval Zeroing Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Match the original by zeroing the interval for `c&0x80` loop records, removing the mech loop start/grace delay; close P8-B16 and P8-B14.

**Architecture:** `Ambience::apply` zeroes `interval_min_ms`/`interval_span_ms` for loop emitters (mirroring Client `0x120BE05D`). One-shot/random bulk is unchanged. Tests/real parser (raw `a=25`) and full ctest.

**Tech Stack:** C++20, doctest, CMake+Ninja.

**Spec:** `docs/specs/2026-12-11-p8b16-loop-interval-design.md`

## Global Constraints

- C++20; `audio` SDL-free; no new deps; no comments.
- Raw SENV `a` must remain in the parser/real test; only the `Ambience` emitter zeroes it for loop.
- Do not change bulk/one-shot random-interval semantics (`c&0x8`, `a<b`).
- Manual audible gate stays the user's.
- Docs UTF-8 no BOM/NUL; commits authorized per task.

---

### Task 1: Zero loop interval in Ambience

**Files:**
- Modify: `src/audio/src/ambience.cpp`
- Test: `tests/audio/test_ambience.cpp`

**Interfaces:**
- Consumes: `LvlEnvSound` flags `c&0x80`/`c&0x8`.
- Produces: loop emitters with `interval_min_ms=0`, `interval_span_ms=0`.

- [x] **Step 1: Write the failing loop-delay test**

Append to `tests/audio/test_ambience.cpp`:

```cpp
TEST_CASE("ambience starts a loop without interval delay") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 25, 40)});

    ambience.update(0.0f, 0.0f, true, 1000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 1);
    CHECK(log[0].loop);
}
```

- [x] **Step 2: Run to verify failure**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*without interval delay*"
```

Expected: FAIL (old code schedules `a*100=2500` and does not open at 1001).

- [x] **Step 3: Zero the interval for loop records**

In `src/audio/src/ambience.cpp` in `apply`, replace:

```cpp
        emitter.flags = sound.c;
        emitter.loop = (sound.c & 0x80u) != 0;
        emitter.interval_min_ms = deciseconds_to_ms(sound.a);
        if ((sound.c & 0x8u) != 0 && sound.a < sound.b)
            emitter.interval_span_ms = deciseconds_to_ms(sound.b - sound.a);
```

with:

```cpp
        emitter.flags = sound.c;
        emitter.loop = (sound.c & 0x80u) != 0;
        if (emitter.loop) {
            emitter.interval_min_ms = 0;
            emitter.interval_span_ms = 0;
        } else {
            emitter.interval_min_ms = deciseconds_to_ms(sound.a);
            if ((sound.c & 0x8u) != 0 && sound.a < sound.b)
                emitter.interval_span_ms = deciseconds_to_ms(sound.b - sound.a);
        }
```

- [x] **Step 4: Run focused tests**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*ambience*"
```

Expected: new test passes; existing scheduler/volume/gate/mute/stop tests pass
(if a test encoded the old loop delay, update its expected timing to the new
behavior without weakening the assertion).

- [x] **Step 5: Run the whole audio suite**

```powershell
build\bin\gl_audio_tests.exe
```

Expected: 0 failed.

- [x] **Step 6: Commit**

```bash
git add src/audio/src/ambience.cpp tests/audio/test_ambience.cpp
git commit -m "fix: zero loop interval for c&0x80 ambience"
```

---

### Task 2: D-129, docs, full verification

**Files:**
- Modify: `docs/DECISIONS.md` (append D-129)
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-8/P8-13/B14/B16)
- Modify: `docs/research/parity-matrix.md` (B14/B16/P8-13)
- Modify: `docs/plans/2026-12-11-p8b16-loop-interval.md` (checkboxes)

**Interfaces:**
- Consumes: Task 1.
- Produces: final B16/B14 closure.

- [x] **Step 1: Append D-129**

```markdown
| D-129 | 2026-12-11 | P8-B16 loop interval: the Client SENV reader `0x120BDBC0` zeroes record `a` when `c&0x80` (`0x120BE05D`); the port now mirrors this in `Ambience::apply` (`interval_min_ms=0`, `interval_span_ms=0` for loop), removing the mech loop start/grace delay. One-shot bulk (`c&0x8`) keeps `a/b` random intervals; raw SENV `a=25` remains parsed/asserted. P8-B16 and P8-B14 closed. | Fixes the P8-B14 Outcome B deviation with the original’s own load-time behavior; no parser/format changes. Research `docs/research/p8b14-mech-interval.md`. |
```

- [x] **Step 2: Run full ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: 23/23 passed, 0 failed; record real time. Close `glgame.exe` if linking fails.

- [x] **Step 3: Update STATUS/PROJECT/audit/matrix**

- STATUS: replace the P8-B16 current block with completed; B16 done, B14 done (fixed); record ctest/focused results and manual gate open.
- PROJECT P8 row: B16/B14 closed.
- Audit P8-8/P8-13: B14 resolved; port P8-8 becomes equivalent (counts likely 7 full/4 partial/1 gap — recompute from the per-row table, do not force).
- Matrix: B14/B16 done; update open-gap lists/counts consistently.
- Tick plan.

- [x] **Step 4: Verify encoding/checkboxes**

```powershell
$files=@('docs/DECISIONS.md','docs/STATUS.md','docs/PROJECT.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/specs/2026-12-11-p8b16-loop-interval-design.md',
         'docs/plans/2026-12-11-p8b16-loop-interval.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b16-loop-interval.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 5: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/parity-audit-p8-2026-12-10.md docs/research/parity-matrix.md \
  docs/specs/2026-12-11-p8b16-loop-interval-design.md \
  docs/plans/2026-12-11-p8b16-loop-interval.md
git commit -m "docs: record P8-B16 loop interval fix"
```

---

## Self-Review

- Spec §2–3 (zero in apply, raw parser preserved) → Task 1.
- Spec §4 (loop timing, bulk regression, real parse, full ctest) → Tasks 1–2.
- Spec §5–6 (D-129, STATUS/PROJECT/matrix, acceptance) → Task 2.
- Spec §7 (test timing updates, grace floor) → Task 1 Step 4.
- No parser or one-shot changes; raw `a=25` real test remains.
