# P8-B7 EAX Reverb Research Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Determine whether the original's EAX calls actually produce an effect on this dsound build, and close P8-B7 as no-op or produce the evidence/model for a separate reverb spec.

**Architecture:** Static Client/DARE extraction, then a 32-bit read-only dsound capability probe for the exact property-set GUIDs/IDs DARE uses. Outcome A/B/C drives the decision; production code is unchanged.

**Tech Stack:** Windows x86 binaries, llvm-objdump/Ghidra, MinGW i686, DirectSound/IKsPropertySet probe.

**Spec:** `docs/specs/2026-12-11-p8b7-eax-research-design.md`

## Global Constraints

- Production code (`src/`, `tools/glgame`) is NOT changed; only docs and a read-only probe in `tools/live`.
- Probe is read-only: it creates its own DirectSound object and queries property support; it does not attach to or modify the game, does not use `WriteProcessMemory`/injection/DRM.
- Evidence: file/SHA/ImageBase/VA/RVA/tool/output; no guessing; unavailable → `unverified`.
- Manual audible judgement is the user's.
- Docs UTF-8 no BOM/NUL; probe `.exe`/captures are git-ignored.
- Commits authorized per task; no push unless requested.

---

### Task 1: Client EAX call sites and parameters

**Files:**
- Create/modify: `docs/research/p8b7-eax.md` (§Client)

**Interfaces:**
- Consumes: `Client.dll`.
- Produces: exact EAX call arguments/config evidence for the decision.

- [x] **Step 1: Disassemble the EAX gate and calls**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd680 --stop-address=0x120bd700 'I:\Games\Златогорье-2\Client.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd4a0 --stop-address=0x120bd4e0 'I:\Games\Златогорье-2\Client.dll'
```

Record: `gv_sound_eax` slot/offset (`[0x12106AFC]+0x8c`), the `env/vol/decay/damp`
arguments to `DARE_SetEAXParameters`, and the per-source `ChannelSetEAXMix`
argument (`+0x1c`/`vol_a`). Identify where the arguments come from (config,
level, constants) or mark unverified.

- [x] **Step 2: Check defaults/config usage**

```powershell
Select-String -Path .local\decomp\client\decompiled.c -Pattern 'EAX|eax|gv_sound_eax' |
  Select-Object -First 40
Get-Content 'I:\Games\Златогорье-2\zlato.ini' -ErrorAction SilentlyContinue |
  Select-String -Pattern 'sound|eax'
```

Record the config file/values if present; otherwise the static default.

- [x] **Step 3: Write the Client section and commit**

Write the evidence into `docs/research/p8b7-eax.md` §Client. Verify encoding.

```powershell
$p="docs/research/p8b7-eax.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: extract P8-B7 EAX client call sites"
```

---

### Task 2: DARE property-set implementation

**Files:**
- Modify: `docs/research/p8b7-eax.md` (§DARE)

**Interfaces:**
- Consumes: `dare.dll`.
- Produces: GUIDs/property IDs/error behavior used by the probe.

- [x] **Step 1: Disassemble the two exports**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10009900 --stop-address=0x10009ad0 'I:\Games\Златогорье-2\dare.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10009810 --stop-address=0x10009900 'I:\Games\Златогорье-2\dare.dll'
```

Record:
- the property-set GUID at VA `0x10024290` and the second GUID at `0x100242a0`
  (dump 16 bytes each; identify EAX/I3DL2 if recognizable);
- property IDs (`0xb`, `2`, `5`, `6` for GUID1; `4` for GUID2);
- the object/`this` used (primary buffer `[0x101610e0]`) and the vtable method
  (`+0x10`, `Set`/`Get`/`QuerySupport` — confirm);
- whether DARE checks the returned HRESULT (it appears to ignore it and still
  returns 1) and what it stores on error.

- [x] **Step 2: Dump GUID bytes**

```powershell
$b=[System.IO.File]::ReadAllBytes('I:\Games\Златогорье-2\dare.dll')
# file offset = RVA for .rdata? check llvm-readobj --sections; adjust:
$ro="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe"
& $ro --sections 'I:\Games\Златогорье-2\dare.dll' | Select-String -Pattern 'Name:|VirtualAddress|PointerToRawData'
```

Record GUID1/GUID2 in the doc and map them to EAX/I3DL2 if known; otherwise keep
the raw 16 bytes.

- [x] **Step 3: Write the DARE section and commit**

```powershell
$p="docs/research/p8b7-eax.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: extract P8-B7 DARE EAX property sets"
```

---

### Task 3: 32-bit DirectSound capability probe

**Files:**
- Create: `tools/live/eax_probe.cpp`
- Modify: `tools/live/README.md`
- Modify: `docs/research/p8b7-eax.md` (§dsound/probe)

**Interfaces:**
- Consumes: GUID RVAs from Task 2 (`0x24290`, `0x242a0`).
- Produces: property support flags; decision input.

- [x] **Step 1: Write the probe**

`tools/live/eax_probe.cpp`:

```cpp
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define INITGUID
#include <windows.h>
#include <dsound.h>
#include <cstdio>
#include <cstring>

#ifndef KSPROPERTY_SUPPORT_GET
#define KSPROPERTY_SUPPORT_GET 1
#define KSPROPERTY_SUPPORT_SET 2
#endif

namespace {
GUID read_guid(HMODULE module, DWORD rva) {
    GUID guid{};
    std::memcpy(&guid, reinterpret_cast<const unsigned char *>(module) + rva, sizeof(guid));
    return guid;
}
void report(const char *name, IKsPropertySet *set, const GUID &guid, ULONG id) {
    if (set == nullptr) {
        std::printf("%s id=%lu no IKsPropertySet\n", name, id);
        return;
    }
    DWORD support = 0;
    const HRESULT hr = set->QuerySupport(guid, id, &support);
    std::printf("%s id=%lu hr=0x%08lx support=0x%08lx set=%d get=%d\n", name, id,
                static_cast<unsigned long>(hr), static_cast<unsigned long>(support),
                (support & KSPROPERTY_SUPPORT_SET) != 0,
                (support & KSPROPERTY_SUPPORT_GET) != 0);
}
} // namespace

int main() {
    HMODULE dare = LoadLibraryA("dare.dll");
    if (dare == nullptr) {
        std::printf("cannot load dare.dll (%lu)\n", static_cast<unsigned long>(GetLastError()));
        return 2;
    }
    const GUID guid1 = read_guid(dare, 0x24290);
    const GUID guid2 = read_guid(dare, 0x242a0);
    IDirectSound8 *ds = nullptr;
    if (FAILED(DirectSoundCreate8(nullptr, &ds, nullptr)) || ds == nullptr) {
        std::printf("DirectSoundCreate8 failed\n");
        return 2;
    }
    ds->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY);
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = 44100;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = 44100 * 2;
    DSBUFFERDESC desc{};
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRL3D | DSBCAPS_STATIC;
    desc.dwBufferBytes = 4096;
    desc.lpwfxFormat = &format;
    IDirectSoundBuffer *secondary = nullptr;
    if (FAILED(ds->CreateSoundBuffer(&desc, &secondary, nullptr)) || secondary == nullptr) {
        std::printf("CreateSoundBuffer(secondary 3D) failed\n");
        ds->Release();
        return 2;
    }
    IDirectSound3DBuffer *buffer3d = nullptr;
    const HRESULT qi3d = secondary->QueryInterface(IID_IDirectSound3DBuffer,
                                                   reinterpret_cast<void **>(&buffer3d));
    std::printf("QueryInterface(IDirectSound3DBuffer) hr=0x%08lx\n",
                static_cast<unsigned long>(qi3d));
    IKsPropertySet *set = nullptr;
    const HRESULT qi = buffer3d != nullptr
                           ? buffer3d->QueryInterface(IID_IKsPropertySet,
                                                      reinterpret_cast<void **>(&set))
                           : E_NOINTERFACE;
    std::printf("QueryInterface(IKsPropertySet) hr=0x%08lx\n",
                static_cast<unsigned long>(qi));
    report("guid1", set, guid1, 0xb);
    report("guid1", set, guid1, 2);
    report("guid1", set, guid1, 5);
    report("guid1", set, guid1, 6);
    report("guid2", set, guid2, 4);
    if (set != nullptr) set->Release();
    if (buffer3d != nullptr) buffer3d->Release();
    secondary->Release();
    ds->Release();
    FreeLibrary(dare);
    return 0;
}
```

- [x] **Step 2: Build and run**

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
  -std=c++20 -O2 -static tools/live/eax_probe.cpp `
  -o tools/live/eax_probe.exe -ldsound -lole32
.\tools\live\eax_probe.exe
```

Expected: prints `QueryInterface` + five `guid*/id/support` lines. If `dare.dll`
is not in the working directory, copy it to a temp dir or run from the game
directory (do not commit it).

- [x] **Step 3: Decide outcome (A/B/C)**

- **A**: `QueryInterface` fails or all relevant `support & KSPROPERTY_SUPPORT_SET`
  are zero → DirectSound does not accept the DARE EAX property sets → original
  EAX is no-op on this system (unless DARE has a software fallback; Task 2
  checks that).
- **B/C**: `SET` is supported for the DARE IDs → EAX can be applied; record the
  flags. B vs C is decided by the manual audible check and the parameter
  mapping (Task 2); if active, stop and propose a separate reverb spec.
- If the probe cannot run (no dsound/device), mark `unverified`, record the
  error, and do not claim no-op.

- [x] **Step 4: Document probe and README, commit**

Add a README section: purpose, 32-bit build, read-only (own DirectSound object,
no game attach), output meaning, `SET`/`GET` flags, `.exe` ignored.

```powershell
$p="docs/research/p8b7-eax.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add tools/live/eax_probe.cpp tools/live/README.md docs/research/p8b7-eax.md
git commit -m "feat: add read-only EAX property support probe"
```

---

### Task 4: Decision record, STATUS/PROJECT, outcome

**Files:**
- Modify: `docs/DECISIONS.md` (append D-126)
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/research/parity-matrix.md` (P8-12/B7)
- Modify: `docs/research/p8b7-eax.md` (final outcome)
- Modify: `docs/plans/2026-12-11-p8b7-eax-research.md` (checkboxes)

**Interfaces:**
- Consumes: Tasks 1–3.
- Produces: final B7 outcome.

- [x] **Step 1: Append D-126 with the actual outcome**

Outcome A (no-op/unsupported):

```markdown
| D-126 | 2026-12-11 | P8-B7 EAX reverb: the game calls `DARE_SetEAXParameters`/`ChannelSetEAXMix` (gated by `gv_sound_eax`), but DARE applies them via DirectSound property sets whose `SET` support is absent on the tested `dsound.dll` (SHA …, probe output …). DARE ignores the HRESULT and returns success, so the original's EAX has no audible effect on this system. Port keeps no EAX/reverb; P8-B7 closed as no-op. | Evidence-based closure avoids adding an unverifiable reverb DSP; if a system/DS3D build supports the property sets, the finding must be revisited. Research `docs/research/p8b7-eax.md`. |
```

Outcome B/C wording: record the measured/support flags, keep B7 open (P2/P3 or new spec), and explicitly state no implementation in this slice.

- [x] **Step 2: Update STATUS/PROJECT/matrix**

- Replace the `Current task — P8-B7` block with a completed research section
  (outcome, evidence, manual gate status).
- Update P8 audit backlog P8-B7 (closed no-op / open with new spec).
- PROJECT P8 row: mention P8-B7 outcome and remaining slices.
- Matrix P8-12 evidence: add the EAX-support result (no change to the
  original-side "game calls EAX").

- [x] **Step 3: Tick plan and verify encoding**

```powershell
$files=@('docs/research/p8b7-eax.md','docs/specs/2026-12-11-p8b7-eax-research-design.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/research/parity-matrix.md','docs/plans/2026-12-11-p8b7-eax-research.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b7-eax-research.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 4: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/p8b7-eax.md docs/research/parity-matrix.md \
  docs/specs/2026-12-11-p8b7-eax-research-design.md \
  docs/plans/2026-12-11-p8b7-eax-research.md
git commit -m "docs: record P8-B7 EAX research outcome"
```

---

## Self-Review

- Spec §2–3 (Client/DARE/dsound + harness if needed) → Tasks 1–3.
- Spec §4 (research gates, GUIDs/IDs/error handling) → Tasks 1–2.
- Spec §5 (outcomes A/B/C) → Task 3 gate and Task 4 decision.
- Spec §6 (harness) → Task 3 capability probe; loopback only if SET is
  supported and audible evidence is still needed (deferred to a follow-up
  spec, not implemented here).
- Spec §7–8 (deliverables/acceptance) → Task 4.
- No production code changes; only the read-only probe + docs.
- No guessed no-op: if the probe cannot run or support is ambiguous, the
  outcome is `unverified`, not A.
