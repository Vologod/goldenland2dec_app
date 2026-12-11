# P8-B2 SENV Parser Body Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Resolve the host runtime vtable `[0x46D864]` to the SENV parser body/function, confirm the `48B→0x3C` mapping, and close B2 or record a discrepancy.

**Architecture:** Static host xrefs/writes to `0x46D864`, a read-only `--peek` mode in `gl_live_capture` to read the live pointer/vtable slots, then disassemble/decompile the resolved function and compare with the port. Docs + a read-only tool only.

**Tech Stack:** llvm-objdump, Ghidra, MinGW i686, live read-only process peek.

**Spec:** `docs/specs/2026-12-11-p8b2-senv-parser-design.md`

## Global Constraints

- Production code NOT changed; docs + read-only `tools/live` peek only.
- Live peek is read-only: `OpenProcess(VM_READ|QUERY)` + `ReadProcessMemory`; no writes/injection/DRM.
- Evidence: file/SHA/ImageBase/VA/RVA/tool/live output; no guessing.
- Docs UTF-8 no BOM/NUL; exe/captures git-ignored; commits authorized per task.

---

### Task 1: Static host vtable/parser xrefs

**Files:**
- Create: `docs/research/p8b2-senv-parser.md`

**Interfaces:**
- Consumes: `GoldenLand.exe`, `Client.dll`.
- Produces: static xref/vtable evidence for Task 2/3.

- [x] **Step 1: Hash and disassemble the call site**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$exe='I:\Games\Златогорье-2\GoldenLand.exe'
Get-FileHash $exe -Algorithm SHA256
& $od -p $exe | Select-String -Pattern 'ImageBase'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x427280 --stop-address=0x427320 $exe
```

Record how `[0x46D864]` is loaded/called and its argument (BLK_SENV pointer).

- [x] **Step 2: Find writes to `[0x46D864]`**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn $exe |
  Select-String -Pattern '46d864|\$0x46d864'
```

Also search Ghidra (import `GoldenLand.exe`, analyze) for references to
`0x0046d864` and the vtable it receives. Record RVAs/instructions; if the
vtable is only set via a runtime path, state that.

- [x] **Step 3: Write static section and commit**

Create `docs/research/p8b2-senv-parser.md` with hashes, call-site and
xref/writer evidence (or documented absence).

```powershell
$p="docs/research/p8b2-senv-parser.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: search P8-B2 SENV parser vtable"
```

---

### Task 2: Read-only `--peek` live mode

**Files:**
- Modify: `tools/live/gl_live_capture.cpp`
- Modify: `tools/live/README.md`

**Interfaces:**
- Produces: `gl_live_capture.exe --peek --pid <pid> --peek-module <dll> --peek-rva <hex> [--peek-count N]`
  (or `--peek-va`), printing bytes.

- [x] **Step 1: Add options/parse**

In `struct Options`:

```cpp
    bool peek = false;
    std::wstring peek_module;
    uint32_t peek_rva = 0;
    uint32_t peek_va = 0;
    bool peek_absolute = false;
    int peek_count = 64;
```

In `parse_args` add `--peek`, `--peek-module`, `--peek-rva`, `--peek-va`,
`--peek-count`; validation: peek requires pid and (`peek_module`+rva or va);
count 1..4096. Add usage lines.

- [x] **Step 2: Implement `run_peek`**

```cpp
int run_peek(const Options &options) {
    HANDLE process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE,
                                 options.pid);
    if (process == nullptr) {
        log_error("OpenProcess(VmRead|Query) failed: " + wide_error(GetLastError()));
        return 2;
    }
    uint32_t address = options.peek_va;
    if (!options.peek_absolute) {
        ModuleInfo module;
        std::string error;
        if (!find_module(options.pid, options.peek_module, module, error)) {
            log_error(error);
            CloseHandle(process);
            return 2;
        }
        address = module.base + options.peek_rva;
        log_info("module " + to_utf8(file_name(module.path)) + " base " +
                 address_string(module.base));
    }
    std::vector<unsigned char> bytes(static_cast<std::size_t>(options.peek_count));
    MemReader mem(process);
    if (!mem.read(address, bytes.data(), bytes.size())) {
        log_error("ReadProcessMemory failed at " + address_string(address));
        CloseHandle(process);
        return 2;
    }
    log_info("peek " + address_string(address) + " (" + std::to_string(bytes.size()) +
             " bytes)");
    for (std::size_t i = 0; i < bytes.size(); i += 16) {
        std::string hex;
        std::string ascii;
        char buf[8];
        for (std::size_t j = 0; j < 16 && i + j < bytes.size(); ++j) {
            std::snprintf(buf, sizeof(buf), "%02x ", bytes[i + j]);
            hex += buf;
            const unsigned char c = bytes[i + j];
            ascii += (c >= 32 && c < 127) ? static_cast<char>(c) : '.';
        }
        std::printf("%s  %s\n", address_string(address + static_cast<uint32_t>(i)).c_str(),
                    (hex + std::string(24 - hex.size(), ' ') + ascii).c_str());
    }
    CloseHandle(process);
    return 0;
}
```

In `run()` dispatch before `price_cw`:

```cpp
    if (options.peek)
        return run_peek(options);
```

- [x] **Step 3: Build/smoke**

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
  -std=c++20 -O2 -static tools/live/gl_live_capture.cpp `
  -o tools/live/gl_live_capture.exe -lpsapi -lshell32
.\tools\live\gl_live_capture.exe --help
```

Expected: help lists peek; invalid args exit 1.

- [x] **Step 4: Commit**

```bash
git add tools/live/gl_live_capture.cpp tools/live/README.md
git commit -m "feat: add read-only process peek to live capture"
```

---

### Task 3: Resolve the parser body and record the result

**Files:**
- Modify: `docs/research/p8b2-senv-parser.md`
- Modify: `docs/DECISIONS.md` (D-133)
- Modify: `docs/research/parity-audit-p8-2026-12-10.md`, `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-11-p8b2-senv-parser.md` (checkboxes)

- [x] **Step 1: Live-read the vtable**

With the game on `l1_1`:

```powershell
Get-Process GoldenLand | Select-Object Id
.\tools\live\gl_live_capture.exe --peek --pid <PID> --peek-module GoldenLand.exe `
  --peek-rva 0x6d864 --peek-count 16
```

`0x46D864` is the absolute VA; the module RVA is `0x6D864`
(ImageBase `0x400000`). Peek takes RVA for `--peek-module`, or the absolute
VA via `--peek-va 0x46d864`.

Record the pointer. If non-null, peek the vtable slots (use `--peek-va` with the
pointer) and resolve each function to GoldenLand.exe/Client.dll base. If null,
load the level and retry; if still null, record `unverified`.

- [x] **Step 2: Identify the function/module**

Use the live pointer and module bases to compute the function RVA; disassemble
with `llvm-objdump` (and Ghidra if needed). Determine whether the vtable points
to the known Client SENV reader `0x120BDBC0` or a host parser. Record:

- vtable address and slots;
- function module/RVA/signature;
- 48-byte read fields and 0x3C writes (or the Client call it dispatches to);
- any discrepancy with the port mapping (P8c/P8-B1).

- [x] **Step 3: Outcome/D-133**

- **A**: parser body resolved and matches `48B→0x3C` / port → B2 closed.
- **B**: resolved but differs → record, open a fix task.
- **C**: vtable/function unresolved → `unverified`, B2 stays partial.

Append D-133 with the actual evidence; update audit P8-5/B2, matrix,
STATUS/PROJECT, and tick the plan.

- [x] **Step 4: Verify encoding and commit**

```powershell
$files=@('docs/research/p8b2-senv-parser.md',
         'docs/specs/2026-12-11-p8b2-senv-parser-design.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-11-p8b2-senv-parser.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b2-senv-parser.md -Pattern '^- \[ \]').Count
```

Expected `nul=0`, `bom=False`, unticked `0`.

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/p8b2-senv-parser.md docs/research/parity-audit-p8-2026-12-10.md \
  docs/research/parity-matrix.md docs/specs/2026-12-11-p8b2-senv-parser-design.md \
  docs/plans/2026-12-11-p8b2-senv-parser.md
git commit -m "docs: record P8-B2 SENV parser result"
```

---

## Self-Review

- Spec §3–4 (static host, live vtable, parser body/mapping) → Tasks 1–3.
- Spec §5 (peek tool) → Task 2.
- Spec §6–7 (D-133, B2 close/open, docs) → Task 3.
- No production code; live read-only; no guessed parser body.
