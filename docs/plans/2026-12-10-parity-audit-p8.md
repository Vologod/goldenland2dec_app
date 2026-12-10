# P8 Audio Parity Audit Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Re-verify every P8a–P8d audio claim against the original binaries, real data, live memory, and the port; update the parity matrix and produce a prioritized backlog.

**Architecture:** Static `llvm-objdump`/Ghidra evidence plus a read-only 32-bit `--audio-scan` mode in `tools/live/gl_live_capture` for the Client audio manager/listener/camera mode. The audit report fills P8-1…P8-15 rows; production code is not changed.

**Tech Stack:** Windows x86 binaries, Ghidra 12.1.4, llvm-objdump, i686 MinGW, doctest (unchanged), docs.

**Spec:** `docs/specs/2026-12-10-parity-audit-p8-design.md`

## Global Constraints

- Production code (`src/`, `tools/glgame`) is NOT changed; only `tools/live/` and docs.
- Every audit claim cites file, SHA-256, ImageBase, VA/RVA, tool, and observed output (or live key/test/decision).
- No guessing: unavailable evidence → `unverified` + backlog, never a fabricated value.
- Live capture is read-only: no `WriteProcessMemory`, remote threads, code patching, injection, or DRM bypass.
- The live tool is 32-bit (`i686-w64-mingw32-g++`), not part of CMake, `.exe`/captures are git-ignored.
- Docs UTF-8 without BOM, no NUL, no literal `\n` artifacts; use write/edit.
- Manual audible gates stay the user's; the agent records status only.
- Commits are authorized per task; no push unless explicitly requested.

---

### Task 1: Baseline — claim inventory and report skeleton

**Files:**
- Create: `docs/research/parity-audit-p8-2026-12-10.md`

**Interfaces:**
- Consumes: `docs/research/parity-matrix.md`, `docs/research/p8a-audio-core-sfx.md`, `p8b-music-ambient.md`, `p8c-positional-audio.md`, `p8c-followup-ambient-scheduling.md`, `p8d-ds3d-distance-pan.md`, DECISIONS D-119…D-123, STATUS P8a–P8d.
- Produces: claim list P8-1…P8-15 and report structure used by Tasks 2–7.

- [x] **Step 1: Write the report skeleton with the 15 rows**

```markdown
# Parity audit P8 (audio) — 2026-12-10

Статус: in progress. Метод: static + data + live + port + manual (D-124).
Источники: Client.dll / Server.dll / GoldenLand.exe / dare.dll / dsound.dll.

## 0. Evidence baseline

| файл | SHA-256 | ImageBase | версия/инструмент |
|---|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | llvm-objdump / Ghidra |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | `0x14000000` | llvm-objdump / Ghidra |
| `GoldenLand.exe` | (record actual hash in Task 2) | (record) | llvm-objdump |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` | llvm-objdump |
| `dsound.dll` | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `0x51080000` | Ghidra / llvm-objdump |

## 1. Claim inventory

| ID | Пункт | Ожидаемый источник | Статус | Evidence | Backlog |
|---|---|---|---|---|---|
| P8-1 | Client imports/calls DARE | Client.dll | unverified | - | - |
| P8-2 | `D_PlaySound` + dialog voice | Client.dll | unverified | - | - |
| P8-3 | Audio path resolver | Client.dll | unverified | - | - |
| P8-4 | `gv_sound_*` slots/defaults | Server/Client/config | unverified | - | - |
| P8-5 | `BLK_SENV` 48B→0x3c | GoldenLand.exe + live | unverified | - | - |
| P8-6 | Listener/camera mode/orientation | Client.dll + live | unverified | - | - |
| P8-7 | Music/day-night streams | Client.dll + data | unverified | - | - |
| P8-8 | Scheduler a,b/flags/timers/group | Client.dll + live | unverified | - | - |
| P8-9 | `vol_a` EAX, `cfg`, effect volume | Client.dll + live | unverified | - | - |
| P8-10 | DARE 3D API mapping/args | Client.dll + dare.dll | unverified | - | - |
| P8-11 | DS3D distance/pan | dsound.dll | unverified | - | - |
| P8-12 | EAX/occlusion/doppler/cone | Client/dare/Server | unverified | - | - |
| P8-13 | Port implementation/tests | src/audio, glgame | unverified | - | - |
| P8-14 | Manual audible gates | user | open | - | - |
| P8-15 | Android audio readiness | port | unverified | - | - |

## 2. P8-1..P8-15 details

(per-claim sections, filled by Tasks 2–6: claim, static evidence, data/live evidence,
port comparison, status, backlog item)

## 3. Findings and backlog

## 4. What was not checked

## 5. Reproduce commands
```

- [x] **Step 2: Verify encoding and commit**

```powershell
$p="docs/research/parity-audit-p8-2026-12-10.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
"nul=" + (($b | Where-Object {$_ -eq 0}).Count)
"bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
git add $p
git commit -m "docs: start P8 audio parity audit"
```

---

### Task 2: Static re-verification — Client.dll ABI and audio calls

**Files:**
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-1…P8-9)

**Interfaces:**
- Consumes: Client.dll.
- Produces: verified Client-side evidence rows.

- [x] **Step 1: Confirm hashes/imports and DARE call surface**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
Get-FileHash 'I:\Games\Златогорье-2\Client.dll' -Algorithm SHA256
& $od -p 'I:\Games\Златогорье-2\Client.dll' | Select-String -Pattern 'ImageBase|Dare.dll|DARE_'
```

Record each imported `DARE_*` and its IAT slot; record `ImageBase`.

- [x] **Step 2: Disassemble the audio call sites**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bef2c --stop-address=0x120bf100 'I:\Games\Златогорье-2\Client.dll'  # resolver
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bc5a4 --stop-address=0x120bccfb 'I:\Games\Златогорье-2\Client.dll'  # scheduler
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bcd1c --stop-address=0x120bd02b 'I:\Games\Златогорье-2\Client.dll'  # listener/volume
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd02c --stop-address=0x120bd652 'I:\Games\Златогорье-2\Client.dll'  # play/schedule
```

For each P8-1..P8-9 record the observed instruction/addresses. Confirm at minimum:
- `D_PlaySound` (`0x1000007`) native dispatch and path (`sounds\dialogs\%s`);
- resolver strip-extension/order `.wav`→`.ogg`;
- `gv_sound_*` config reads and defaults (`music=35`, `effect=100`, `fading=300`);
- listener `+0x38/+0x3c`, `+0x44..+0x64`, camera mode `+0x34`, `Set3DPosition/Apply3D`;
- scheduler flags `0x1/0x2/0x4/0x8/0x40/0x80/0x100`, `+0x04/+0x74/+0x78`,
  intervals `a,b`, group `+0x38`, `vol_b` (`+0x20`), `vol_a` (`+0x1c`) → EAX;
- `cfg = DAT_12106b08+0x8c`.

- [x] **Step 3: Verify `GoldenLand.exe` owns SENV parsing and hash it**

```powershell
Get-FileHash 'I:\Games\Златогорье-2\GoldenLand.exe' -Algorithm SHA256
& $od -p 'I:\Games\Златогорье-2\GoldenLand.exe' | Select-String -Pattern 'ImageBase'
& $od -s -j .rdata 'I:\Games\Златогорье-2\GoldenLand.exe' | `
  Select-String -Pattern 'SENV|dayloop|nightloop|environment'
```

Record the string offsets/VAs. For xrefs/parser, reuse the Ghidra
`FindStrings.java`/`Xrefs.java`/`DecompileAt.java` scripts from
`docs/plans/2026-12-10-p8d-ds3d-distance-pan.md` (Task 1) against
`GoldenLand.exe`. If the parser cannot be located statically, rely on the
live `BLK_SENV→0x3c` capture (Task 6) and mark P8-5 `partial` with both
sources; do not invent a parser location.

- [x] **Step 4: Fill the report rows and commit**

For each of P8-1..P8-9 update status/evidence/backlog in the report. Use
`verified` only with an address/instruction or live/test evidence; otherwise
`partial`/`unverified` plus a backlog item.

```powershell
$p="docs/research/parity-audit-p8-2026-12-10.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: audit P8 Client.dll audio calls"
```

---

### Task 3: Static re-verification — DARE and DS3D

**Files:**
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-10…P8-12)

**Interfaces:**
- Consumes: dare.dll, dsound.dll.
- Produces: verified DARE/DS3D evidence rows.

- [x] **Step 1: Re-run DARE call/argument checks**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10008d70 --stop-address=0x10008f20 'I:\Games\Златогорье-2\dare.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10005c20 --stop-address=0x10005e40 'I:\Games\Златогорье-2\dare.dll'
```

Record: min/max distance/cone/out-vol mapping, listener commit, negative
factor handling, rolloff/doppler, and how `SamplePlay3DEx`/`StreamPlay` are called.

- [x] **Step 2: Re-confirm DS3D distance/pan against the current dsound SHA**

Use the Task 1 DS3D research (`docs/research/p8d-ds3d-distance-pan.md`) as the
baseline; re-run the exact Ghidra/disassembly commands and confirm:
- `gain=min/(min+rolloff(d−min))`, `d<=min→1`, `d>max→mute`;
- tangent pan `t=tan((A/(A+B))·π/2)`, `g_neg=w/(1+t)`, `g_pos=w·t/(1+t)`;
- near-field `r=sqrt(x_ms²+z_ms²)<2.5`, `w=r/5+0.5`, second pass `angle+π`;
- stereo geometry `[−90,+90]` remains an assumption (record as `partial` unless a
  live/runtime read confirms it).

- [x] **Step 3: Check EAX/occlusion/doppler/cone usage in the game**

Search Client.dll for `DARE_SetEAXParameters`, `DARE_ChannelSetEAXMix`,
`DARE_ChannelSetObstruction*`, `DARE_ChannelSetOcclusion*`, `DARE_Set3DAlgorithm`,
`DARE_SetSpeakerConfig`, doppler/velocity setters. For each: call site or `not used`;
record whether the port models it (P8-12).

- [x] **Step 4: Fill rows and commit**

```powershell
$p="docs/research/parity-audit-p8-2026-12-10.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: audit P8 DARE and DS3D behavior"
```

---

### Task 4: Port comparison — implementation and tests

**Files:**
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-13…P8-15)

**Interfaces:**
- Consumes: `src/audio`, `src/platform`, `tools/glgame`, `tests/audio`, `tests/assets`.
- Produces: per-claim port coverage/gaps.

- [x] **Step 1: Inventory port audio units and tests**

```powershell
Get-ChildItem -Recurse src\audio,tests\audio | Select-Object FullName
Select-String -Path src\audio\src\*.cpp,src\audio\include\gl\audio\*.hpp -Pattern 'class |struct |void |bool |float '
```

Record the units: `Mixer`, `SoundBank`, `Soundscape`, `Ambience`, `AudioDevice`,
stream/decoders, path resolver; and the test executables (`gl_audio_tests`,
`gl_audio_real_tests`, real assets tests).

- [x] **Step 2: Compare each P8-1..P8-12 claim to port code/tests**

For each row record: implemented? tested (which test case)? deviation? For example:
- path resolver order/casefold → `test_audio_path`;
- loop/one-shot/intervals/flags → `test_ambience` scheduler cases;
- `vol_b`/effect volume/cfg==0 → ambience volume cases;
- listener/camera z/orientation → mixer/ambience z/pan cases;
- DS3D inverse/tangent/near-field → mixer positional cases;
- EAX/occlusion/doppler/surround/camera2 → `not modeled` + backlog.

- [x] **Step 3: Record manual audible gate status**

P8-14: `open` for P8a–P8d unless the STATUS explicitly records a user pass.
Never claim a manual pass.

- [x] **Step 4: Record Android audio readiness (P8-15)**

Check SDL audio backend usage, device open/reopen, suspend/resume hooks present or
absent; list gaps as backlog for P9.

- [x] **Step 5: Commit**

```powershell
$p="docs/research/parity-audit-p8-2026-12-10.md"
git add $p
git commit -m "docs: compare P8 port implementation and tests"
```

---

### Task 5: Live capture — `--audio-scan` mode

**Files:**
- Modify: `tools/live/gl_live_capture.cpp`
- Modify: `tools/live/README.md`

**Interfaces:**
- Produces: 32-bit `gl_live_capture.exe --audio-scan --pid <pid> --out <file>`,
  format `gl-audio-live-1`, used by Task 6.

- [x] **Step 1: Add constants/structs/options**

Add near the existing constants:

```cpp
constexpr uint32_t kAudioManagerRva = 0x110f14;
constexpr uint32_t kAudioConfigRva = 0x106b08;
constexpr uint32_t kAudioRecordStride = 0x3c;
constexpr uint32_t kAudioMaxRecords = 4096;
constexpr int kAudioPollMs = 200;
```

Add to `struct Options`:

```cpp
    bool audio_scan = false;
```

Add structs:

```cpp
struct AudioRecord {
    uint32_t id = 0;
    uint32_t timer = 0;
    uint32_t timer_other = 0;
    float x = 0, y = 0, z = 0;
    float radius = 0, vol_a = 0, vol_b = 0, min_dist = 0, max_dist = 0;
    uint32_t a = 0, b = 0, c = 0, d = 0;
};

struct AudioSnapshot {
    bool manager_read = false;
    uint32_t manager = 0;
    uint32_t count = 0;
    uint32_t mode = 0;
    uint32_t listener_cell_x = 0;
    uint32_t listener_cell_y = 0;
    float listener_x = 0, listener_y = 0, listener_z = 0;
    float front_x = 0, front_y = 0, front_z = 0;
    float top_x = 0, top_y = 0, top_z = 0;
    uint32_t timer_now = 0;
    uint32_t timer_prev = 0;
    std::optional<uint32_t> effect_volume;
    std::vector<AudioRecord> records;
    std::vector<std::string> warnings;
};
```

- [x] **Step 2: Parse `--audio-scan` and validate**

Add in `parse_args` before `--price-cw`:

```cpp
        } else if (key == L"--audio-scan") {
            options.audio_scan = true;
```

After the required `--pid` check (before the `price_cw` validation block) add:

```cpp
    if (options.audio_scan) {
        if (!have_out) {
            error = "--out is required with --audio-scan";
            return false;
        }
        if (options.price_cw || options.scan_only) {
            error = "--audio-scan cannot be combined with --price-cw/--scan-only";
            return false;
        }
        return true;
    }
```

Add usage lines in `print_usage`:

```
  gl_live_capture.exe --audio-scan --pid <pid> --out <file>
                      [--client <dll>] [--timeout <sec>]
...
  --audio-scan         Read the Client audio manager/listener snapshot (read-only)
```

- [x] **Step 3: Implement the snapshot/read/write functions**

Add before `run()`:

```cpp
bool read_audio_manager(const MemReader &mem, const ModuleInfo &client, AudioSnapshot &out) {
    out = AudioSnapshot{};
    uint32_t manager = 0;
    if (!mem.u32(client.base + kAudioManagerRva, manager) || manager == 0) {
        out.warnings.push_back("audio manager pointer is null");
        return false;
    }
    out.manager = manager;
    uint32_t array = 0;
    uint32_t count = 0;
    if (!mem.u32(manager + 0x04, array) || !mem.u32(manager + 0x08, count)) {
        out.warnings.push_back("audio manager array/count unreadable");
        return false;
    }
    if (count > kAudioMaxRecords) {
        out.warnings.push_back("audio record count out of range");
        return false;
    }
    if (count != 0 && array == 0) {
        out.warnings.push_back("audio record array is null");
        return false;
    }
    uint32_t mode = 0, lx = 0, ly = 0, now = 0, prev = 0;
    if (!mem.u32(manager + 0x34, mode) || !mem.u32(manager + 0x38, lx) ||
        !mem.u32(manager + 0x3c, ly)) {
        out.warnings.push_back("camera mode/listener cells unreadable");
        return false;
    }
    out.mode = mode;
    out.listener_cell_x = lx;
    out.listener_cell_y = ly;
    float listener[6] = {};
    const uint32_t listener_offsets[6] = {0x44, 0x48, 0x4c, 0x50, 0x54, 0x58};
    for (int i = 0; i < 6; ++i) {
        if (!mem.read(manager + listener_offsets[i], &listener[i], sizeof(float))) {
            out.warnings.push_back("listener position/orientation unreadable");
            return false;
        }
    }
    out.listener_x = listener[0];
    out.listener_y = listener[1];
    out.listener_z = listener[2];
    out.front_x = listener[3];
    out.front_y = listener[4];
    out.front_z = listener[5];
    if (!mem.read(manager + 0x5c, &out.top_x, sizeof(float)) ||
        !mem.read(manager + 0x60, &out.top_y, sizeof(float)) ||
        !mem.read(manager + 0x64, &out.top_z, sizeof(float)) ||
        !mem.u32(manager + 0x74, now) || !mem.u32(manager + 0x78, prev)) {
        out.warnings.push_back("listener top/timers unreadable");
        return false;
    }
    out.timer_now = now;
    out.timer_prev = prev;
    uint32_t config = 0;
    if (mem.u32(client.base + kAudioConfigRva, config) && config != 0) {
        uint32_t volume = 0;
        if (mem.u32(config + 0x8c, volume)) out.effect_volume = volume;
    }
    out.records.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t base = array + i * kAudioRecordStride;
        AudioRecord r;
        if (!mem.u32(base + 0x00, r.id) || !mem.u32(base + 0x04, r.timer) ||
            !mem.u32(base + 0x08, r.timer_other) ||
            !mem.read(base + 0x0c, &r.x, sizeof(float)) ||
            !mem.read(base + 0x10, &r.y, sizeof(float)) ||
            !mem.read(base + 0x14, &r.z, sizeof(float)) ||
            !mem.read(base + 0x18, &r.radius, sizeof(float)) ||
            !mem.read(base + 0x1c, &r.vol_a, sizeof(float)) ||
            !mem.read(base + 0x20, &r.vol_b, sizeof(float)) ||
            !mem.read(base + 0x24, &r.min_dist, sizeof(float)) ||
            !mem.read(base + 0x28, &r.max_dist, sizeof(float)) ||
            !mem.u32(base + 0x2c, r.a) || !mem.u32(base + 0x30, r.b) ||
            !mem.u32(base + 0x34, r.c) || !mem.u32(base + 0x38, r.d)) {
            out.warnings.push_back("audio record unreadable at index " + std::to_string(i));
            return false;
        }
        out.records.push_back(r);
    }
    out.count = count;
    out.manager_read = true;
    return true;
}

bool write_audio_capture(const std::filesystem::path &path,
                         const ModuleInfo &client, const AudioSnapshot &snapshot) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "# gl-audio-live-capture v1\n";
    out << "# source=gl_live_capture read-only\n";
    out << "# client_base=0x" << std::hex << client.base << std::dec << "\n";
    out << "format=gl-audio-live-1\n";
    out << "manager=0x" << std::hex << snapshot.manager << std::dec << "\n";
    out << "count=" << snapshot.count << "\n";
    out << "camera_mode=" << snapshot.mode << "\n";
    out << "listener_cells=" << snapshot.listener_cell_x << "," << snapshot.listener_cell_y << "\n";
    out << "listener_pos=" << snapshot.listener_x << "," << snapshot.listener_y << ","
        << snapshot.listener_z << "\n";
    out << "listener_front=" << snapshot.front_x << "," << snapshot.front_y << ","
        << snapshot.front_z << "\n";
    out << "listener_top=" << snapshot.top_x << "," << snapshot.top_y << ","
        << snapshot.top_z << "\n";
    out << "timer_now=" << snapshot.timer_now << "\n";
    out << "timer_prev=" << snapshot.timer_prev << "\n";
    if (snapshot.effect_volume)
        out << "effect_volume=" << *snapshot.effect_volume << "\n";
    else
        out << "# effect_volume=unavailable\n";
    for (const AudioRecord &r : snapshot.records) {
        out << "sound=" << r.id << "|" << r.timer << "|" << r.timer_other << "|" << r.x
            << "|" << r.y << "|" << r.z << "|" << r.radius << "|" << r.vol_a << "|"
            << r.vol_b << "|" << r.min_dist << "|" << r.max_dist << "|" << r.a << "|"
            << r.b << "|" << r.c << "|" << r.d << "\n";
    }
    for (const std::string &warning : snapshot.warnings)
        out << "# warning=" << warning << "\n";
    out << "# client_module=" << to_utf8(client.path) << "\n";
    return out.good();
}

int run_audio(const Options &options) {
    if (!enable_debug_privilege())
        log_warn("SeDebugPrivilege is not available; read may still work");
    ModuleInfo client;
    std::string error;
    if (!find_module(options.pid, options.client_dll, client, error)) {
        log_error(error);
        return 2;
    }
    log_info("target PID " + std::to_string(options.pid) + ", " + to_utf8(file_name(client.path)) +
             " base " + address_string(client.base));
    HANDLE process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, options.pid);
    if (process == nullptr) {
        log_error("OpenProcess(VmRead|Query) failed: " + wide_error(GetLastError()));
        return 2;
    }
    MemReader mem(process);
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(options.timeout_seconds);
    AudioSnapshot snapshot;
    bool ok = false;
    while (std::chrono::steady_clock::now() < deadline) {
        if (read_audio_manager(mem, client, snapshot) && snapshot.count > 0) {
            ok = true;
            break;
        }
        Sleep(kAudioPollMs);
    }
    const std::filesystem::path path(std::wstring(options.out_path));
    const bool written = write_audio_capture(path, client, snapshot);
    if (!written) {
        log_error("cannot write audio capture " + to_utf8(options.out_path));
        CloseHandle(process);
        return 5;
    }
    log_info("audio capture: manager=" + address_string(snapshot.manager) +
             " records=" + std::to_string(snapshot.count) +
             " camera_mode=" + std::to_string(snapshot.mode) + (ok ? "" : " (incomplete)"));
    for (const std::string &warning : snapshot.warnings) log_warn(warning);
    CloseHandle(process);
    return ok ? 0 : 3;
}
```

In `run()` before `if (options.price_cw)` add:

```cpp
    if (options.audio_scan)
        return run_audio(options);
```

- [x] **Step 4: Update README**

Add this section to `tools/live/README.md`:

```markdown
## Audio snapshot capture (`--audio-scan`)

Read-only snapshot of the Client audio manager for the P8 parity audit.

```powershell
.\tools\live\gl_live_capture.exe --audio-scan --pid <pid> `
    --out "$env:TEMP\audio-l1_1.txt" [--timeout 120]
```

- Requires the 32-bit game running with a level loaded (or load it while the tool
  polls). It uses `OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_INFORMATION)` and
  `ReadProcessMemory` only; no breakpoints, `WriteProcessMemory`, remote threads,
  injection, or DRM bypass.
- Reads `Client.dll` base (ASLR-safe), `DAT_12110f14` manager (`+0x04` array,
  `+0x08` count, stride `0x3c`), listener cells/pos/front/top, camera mode `+0x34`,
  timers `+0x74/+0x78`, and `DAT_12106b08+0x8c` effect volume when readable.
- Output format `gl-audio-live-1`: `manager`, `count`, `camera_mode`,
  `listener_cells`, `listener_pos`, `listener_front`, `listener_top`,
  `timer_now`, `timer_prev`, `effect_volume` (or `# effect_volume=unavailable`),
  and one `sound=id|timer|timer_other|x|y|z|radius|vol_a|vol_b|min|max|a|b|c|d`
  row per record. `# warning=` rows explain unreadable fields.
- Exit codes: 0 capture written, 2 module/process error, 3 timeout/incomplete,
  5 write error.
```

- [x] **Step 5: Build and smoke**

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/gl_live_capture.cpp `
    -o tools/live/gl_live_capture.exe -lpsapi -lshell32
.\tools\live\gl_live_capture.exe --help
.\tools\live\gl_live_capture.exe --audio-scan --pid 1
```

Expected: build OK; help lists `--audio-scan`; the second command errors with
`--out is required with --audio-scan` (exit 1).

- [x] **Step 6: Commit**

```bash
git add tools/live/gl_live_capture.cpp tools/live/README.md
git commit -m "feat: add read-only audio scan to live capture tool"
```

---

### Task 6: Live capture run and recording

**Files:**
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (live values)

**Interfaces:**
- Consumes: Task 5 tool; running GoldenLand.exe with `l1_1`.
- Produces: live evidence for P8-5/P8-6/P8-8/P8-9.

- [x] **Step 1: Capture (user-assisted if needed)**

```powershell
Get-Process GoldenLand | Select-Object Id,ProcessName
.\tools\live\gl_live_capture.exe --audio-scan --pid <PID> `
    --out "$env:TEMP\audio-l1_1.txt" --timeout 120
```

The user loads `l1_1` before/while the tool polls. If the game cannot be run or
the manager stays empty, record the exact failure and mark the live rows
`unverified` with a backlog item; do not fabricate values.

- [x] **Step 2: Record live values in the report**

Copy the actual `camera_mode`, listener cells/pos/front/top, timers, effect volume,
and the record fields (`timer`, `timer_other`, `radius`, `vol_a`, `vol_b`,
`min/max`, `a,b,c,d`) into the P8-5/P8-6/P8-8/P8-9 rows, with the capture path and
timestamp. Compare against the port/tests; differences become backlog items.

- [x] **Step 3: Commit**

```powershell
$p="docs/research/parity-audit-p8-2026-12-10.md"
git add $p
git commit -m "docs: record P8 live audio oracle"
```

---

### Task 7: Consolidate — matrix, backlog, D-124, encoding

**Files:**
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/DECISIONS.md`
- Modify: `docs/research/parity-audit-p8-2026-12-10.md`
- Modify: `docs/plans/2026-12-10-parity-audit-p8.md` (checkboxes)

**Interfaces:**
- Consumes: Tasks 1–6.
- Produces: finalized audit records and prioritized backlog.

- [x] **Step 1: Replace the stale P8 matrix row**

Replace `| P8 | аудио | ... | missing |` with `P8-1`…`P8-15` rows (status +
evidence + backlog reference). Keep the matrix vocabulary exactly
(`verified/partial/unverified/missing/contradicted/superseded`).

- [x] **Step 2: Add the backlog to STATUS**

Replace the `Current task — Parity audit P8` block with a completed audit
section and a `P8 audit backlog` table. Each item: ID, priority
**P0/P1/P2/P3**, subsystem, evidence, acceptance, verification command,
dependencies.

- [x] **Step 3: Append D-124**

```markdown
| D-124 | 2026-12-10 | Parity audit program (full re-verification): each accepted subproject is audited in slices by re-deriving claims from the original binaries/data/live memory and comparing to the port, not by trusting prior docs. Evidence levels: static (file/SHA/VA/RVA/tool/output), data (0/N sweeps), live (read-only process capture), port (code/tests), manual (user gates). Status vocabulary `verified/partial/unverified/missing/contradicted/superseded`; backlog priorities P0 (wrong core behavior), P1 (campaign parity), P2 (robustness/UI), P3 (docs). No guessing: unavailable evidence is `unverified`. First slice: P8 (spec `docs/specs/2026-12-10-parity-audit-p8-design.md`, report `docs/research/parity-audit-p8-2026-12-10.md`). | Prevents accepted-but-unverified behavior from being treated as parity; keeps the matrix and backlog evidence-based and actionable. |
```

- [x] **Step 4: Update PROJECT P8 row and verify encoding/checkboxes**

Append a one-line P8 audit result to the P8 row (report/backlog/D-124).

```powershell
$files=@('docs/research/parity-audit-p8-2026-12-10.md',
         'docs/research/parity-matrix.md','docs/STATUS.md','docs/PROJECT.md',
         'docs/DECISIONS.md','docs/plans/2026-12-10-parity-audit-p8.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-10-parity-audit-p8.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 5: Commit**

```bash
git add docs/research/parity-audit-p8-2026-12-10.md docs/research/parity-matrix.md \
  docs/STATUS.md docs/PROJECT.md docs/DECISIONS.md docs/plans/2026-12-10-parity-audit-p8.md
git commit -m "docs: finalize P8 parity audit and backlog"
```

---

## Self-Review

- Spec §1–2 (goal/P8-1…P8-15) → Tasks 1–6.
- Spec §3 (static/data/live/port/manual, no guessing) → Tasks 2–4, 6, and the
  report status rules in Task 1.
- Spec §4 (`--audio-scan`, read-only, format/exit codes) → Task 5.
- Spec §5 (report/matrix/backlog/D-124/tool) → Tasks 1, 5, 7.
- Spec §6 (acceptance) → Tasks 4–7.
- Spec §8 (risks: live unavailable → unverified; dsound version; speaker
  geometry) → Tasks 3, 6 and STATUS backlog.
- No production code is touched; the only code change is the 32-bit live tool.
- The report is the single place where claims become `verified`; every status
  must cite an address/live key/test/decision.
