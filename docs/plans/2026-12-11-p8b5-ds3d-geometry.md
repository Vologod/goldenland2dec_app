# P8-B5 DS3D Speaker Geometry Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Confirm the original’s DS3D speaker configuration/geometry (stereo `[-90,+90]` or otherwise) with static DARE evidence and a read-only 32-bit probe, then close or reopen P8-B5/P8-11.

**Architecture:** Disassemble DARE `GetSpeakerConfig`/`SetSpeakerConfig`/`Init`, build a small probe that loads DARE, initializes its own audio, and prints `DSSPEAKER_CONFIG/GEOMETRY`; map config to speaker angles. Docs only plus the read-only probe.

**Tech Stack:** llvm-objdump, Ghidra, MinGW i686, DARE exports, dsound.h speaker macros.

**Spec:** `docs/specs/2026-12-11-p8b5-ds3d-geometry-design.md`

## Global Constraints

- Production code (`src/`, `tools/glgame`) NOT changed; docs + `tools/live` probe only.
- Probe is read-only: loads `dare.dll`, initializes its own audio; no game attach/writes/injection/DRM.
- If geometry is not stereo, record it and open a backlog; do not change the pan code here.
- Docs UTF-8 no BOM/NUL; probe exe/captures git-ignored.
- Commits authorized per task.

---

### Task 1: Static DARE speaker config

**Files:**
- Create: `docs/research/p8b5-ds3d-geometry.md`

**Interfaces:**
- Consumes: `dare.dll`, `dsound.dll`/Wine geometry reference.
- Produces: config storage/API evidence for Task 2.

- [x] **Step 1: Disassemble the exports**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$dare='I:\Games\Златогорье-2\dare.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1000a3f0 --stop-address=0x1000a500 $dare
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1000a2b0 --stop-address=0x1000a3f0 $dare
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10002b80 --stop-address=0x10002d00 $dare
```

Record: the config global/field, whether `GetSpeakerConfig` calls
`IDirectSound8::GetSpeakerConfig`, and where `SetSpeakerConfig` stores/forwards
it. Confirm `DARE_Init` initializes speaker config.

- [x] **Step 2: Map config to speaker geometry**

Using dsound.h macros (`DSSPEAKER_CONFIG`, `DSSPEAKER_GEOMETRY`) and the
Wine/dsound reference, record what geometry each config implies. Expected:
`DSSPEAKER_STEREO|DSSPEAKER_GEOMETRY_WIDE` → angles `[-90°,+90°]`
(matching the port assumption); other configs → different geometry.

- [x] **Step 3: Write the static section and commit**

Create `docs/research/p8b5-ds3d-geometry.md` with hashes/RVAs/globals and the
config→geometry mapping. If the global is not found, state what was searched.

```powershell
$p="docs/research/p8b5-ds3d-geometry.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: extract P8-B5 DARE speaker config"
```

---

### Task 2: Read-only speaker probe

**Files:**
- Create: `tools/live/speaker_probe.cpp`
- Modify: `tools/live/README.md`
- Modify: `docs/research/p8b5-ds3d-geometry.md`

**Interfaces:**
- Produces: probe output `config/geometry` for the current system.

- [x] **Step 1: Write the probe**

> Superseded: this pre-fix sketch is kept for history; the committed
> `tools/live/speaker_probe.cpp` is authoritative (D-130).

```cpp
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dsound.h>
#include <cstdio>

namespace {
using InitFn = int(__stdcall *)(int, int, unsigned, HWND);
using FreeFn = int(__stdcall *)();

const char *config_name(DWORD config) {
    switch (DSSPEAKER_CONFIG(config)) {
    case DSSPEAKER_DIRECTOUT: return "directout";
    case DSSPEAKER_HEADPHONE: return "headphone";
    case DSSPEAKER_MONO: return "mono";
    case DSSPEAKER_QUAD: return "quad";
    case DSSPEAKER_STEREO: return "stereo";
    case DSSPEAKER_SURROUND: return "surround";
    case DSSPEAKER_5POINT1: return "5.1";
    case DSSPEAKER_7POINT1: return "7.1";
    default: return "unknown";
    }
}

const char *geometry_name(DWORD config) {
    switch (DSSPEAKER_GEOMETRY(config)) {
    case DSSPEAKER_GEOMETRY_MIN: return "min";
    case DSSPEAKER_GEOMETRY_NARROW: return "narrow";
    case DSSPEAKER_GEOMETRY_WIDE: return "wide";
    case DSSPEAKER_GEOMETRY_MAX: return "max";
    default: return "unknown";
    }
}
} // namespace

int main() {
    HMODULE dare = LoadLibraryA("dare.dll");
    if (dare == nullptr) {
        std::printf("cannot load dare.dll (%lu)\n", static_cast<unsigned long>(GetLastError()));
        return 2;
    }
    auto init = reinterpret_cast<InitFn>(GetProcAddress(dare, "_DARE_Init@16"));
    auto free_fn = reinterpret_cast<FreeFn>(GetProcAddress(dare, "_DARE_Free@0"));
    auto get_config = reinterpret_cast<int(__stdcall *)(DWORD *)>(
        GetProcAddress(dare, "_DARE_GetSpeakerConfig@4"));
    if (init == nullptr || free_fn == nullptr || get_config == nullptr) {
        std::printf("missing dare exports\n");
        FreeLibrary(dare);
        return 2;
    }
    if (!init(0, 44100, 0, nullptr)) {
        std::printf("DARE_Init failed\n");
        FreeLibrary(dare);
        return 3;
    }
    DWORD config = 0;
    if (!get_config(&config)) {
        std::printf("DARE_GetSpeakerConfig failed\n");
        free_fn();
        FreeLibrary(dare);
        return 3;
    }
    std::printf("speaker_config=0x%08lx config=%lu(%s) geometry=%lu(%s)\n",
                static_cast<unsigned long>(config),
                static_cast<unsigned long>(DSSPEAKER_CONFIG(config)), config_name(config),
                static_cast<unsigned long>(DSSPEAKER_GEOMETRY(config)),
                geometry_name(config));
    free_fn();
    FreeLibrary(dare);
    return config_name(config)[0] != 'u' ? 0 : 4;
}
```

- [x] **Step 2: Build 32-bit**

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
  -std=c++20 -O2 -static tools/live/speaker_probe.cpp `
  -o tools/live/speaker_probe.exe
```

- [x] **Step 3: Run from the game directory**

```powershell
Push-Location 'I:\Games\Златогорье-2'
& 'I:\goldenland2dec\tools\live\speaker_probe.exe'
Pop-Location
```

Record the exact output. Do not copy/commit `dare.dll`; the exe is git-ignored.

- [x] **Step 4: Outcome**

- **A**: config is stereo/headphone (geometry wide) → `[-90,+90]` confirmed by
  config + Wine/dsound geometry; P8-B5 closes, P8-11 speaker-geometry upgraded.
- **B**: other config (surround/narrow) → record; open backlog; do not change
  the port.
- **C**: Init/GetSpeakerConfig fails or config unknown → unverified.

Document probe/README and the outcome in the research doc.

- [x] **Step 5: Commit**

```bash
git add tools/live/speaker_probe.cpp tools/live/README.md docs/research/p8b5-ds3d-geometry.md
git commit -m "feat: add read-only DARE speaker config probe"
```

---

### Task 3: D-130, docs, matrix/STATUS/PROJECT

**Files:**
- Modify: `docs/DECISIONS.md` (append D-130)
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-11/B5)
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-11-p8b5-ds3d-geometry.md` (checkboxes)

- [x] **Step 1: Append D-130**

Outcome A:

```markdown
| D-130 | 2026-12-11 | P8-B5 DS3D speaker geometry: DARE `GetSpeakerConfig`/`SetSpeakerConfig` and the 32-bit probe show the original’s DS3D speaker config is stereo/headphone geometry wide (output `speaker_config=0x…`), which maps to `[-90°,+90°]` speaker angles; the port’s stereo pan assumption is confirmed. P8-B5 closed; P8-11 speaker-geometry caveat removed/upgraded. No production code change. | Closes the last P8-11 partial on stereo geometry with runtime evidence. Research `docs/research/p8b5-ds3d-geometry.md`. |
```

Outcome B: record the actual config; keep P8-B5 open with a P2 task (port stereo
pan may be wrong on that system); no code here.

- [x] **Step 2: Update audit/matrix/STATUS/PROJECT**

- P8-11 speaker-geometry caveat: closed (A) or open with new task (B).
- P8-B5 backlog row done/open.
- Remove B5 from open-gap lists when closed.
- PROJECT P8 row note the result.

- [x] **Step 3: Tick plan and verify encoding**

```powershell
$files=@('docs/research/p8b5-ds3d-geometry.md',
         'docs/specs/2026-12-11-p8b5-ds3d-geometry-design.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-11-p8b5-ds3d-geometry.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b5-ds3d-geometry.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 4: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/p8b5-ds3d-geometry.md docs/research/parity-audit-p8-2026-12-10.md \
  docs/research/parity-matrix.md docs/specs/2026-12-11-p8b5-ds3d-geometry-design.md \
  docs/plans/2026-12-11-p8b5-ds3d-geometry.md
git commit -m "docs: record P8-B5 speaker geometry result"
```

---

## Self-Review

- Spec §2–3 (evidence/scope) → Tasks 1–2.
- Spec §4 (static config, probe, geometry mapping) → Tasks 1–2.
- Spec §5 (A/B/C) → Task 2 and Task 3 D-130.
- Spec §6–7 (deliverables/acceptance) → Task 3.
- Probe is read-only and outside production; if B, a separate task is created.
- No guessed geometry: if config/angles unavailable, outcome C.
