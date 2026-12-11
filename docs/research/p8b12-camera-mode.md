# P8-B12 — writer/trigger of audio-manager `+0x34` (camera mode) and `+0x40` (mode-2 height)

- **Date:** 2026-12-11
- **Task:** P8-B12 Task 1 (research, docs-only)
- **Verdict:** `manager+0x34` (camera mode) and `manager+0x40` (listener height for mode 2)
  are written **only in the audio-manager constructor**. No writer/trigger exists in
  `Client.dll` or `GoldenLand.exe`; the host receives the manager pointer but only calls
  its virtual methods (SENV reader, destructor). Live shows `mode=2`, `z=30.0f` at every
  observed camera state. **Mode 2 is the proven default; dynamic switching is unverified.**
  Task 3 must use mode 2.

## 0. Provenance

| File | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` |
| `Server.dll` (not used here) | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | — |

Tools: `llvm-objdump` (llvm-mingw-20261006), Ghidra 12.1.4 headless, existing
`.local/decomp/client/decompiled.c` export, `tools/live/gl_live_capture.exe --audio-scan`
(read-only `ReadProcessMemory`). No `WriteProcessMemory`/injection/DRM was used.

RVA = VA − ImageBase (Client: `0x12000000`, host: `0x00400000`).

## 1. Static Client — constructor writes both fields (PROVEN)

The audio manager is a 0x88-byte object allocated and constructed in the client init
(`FUN_120caac0`, RVA `0xcaac0`): `FUN_12003f58(0x88,...)` then `FUN_120be6c4(local_18)`,
stored into the global pointer `DAT_12110f14` (`decompiled.c:132090-132098`).
The class vtable is `PTR_LAB_12131e70` (`*param_1 = &PTR_LAB_12131e70`, `0x120be6c4`).

Constructor `FUN_120be6c4` = VA `0x120be6c4` / RVA `0xbe6c4`
(`decompiled.c:124071-124106`). `llvm-objdump` confirms the two stores directly:

```
120be6db:   mov dword ptr [esi + 0x40], 0x41f00000   ; +0x40 = 30.0f
...
120be748:   mov dword ptr [esi + 0x34], 0x2          ; +0x34 = camera_mode = 2
120be74f:   mov edx, 0x64
120be754:   mov dword ptr [esi + 0x80], edx          ; +0x80 = 100
```

`esi` = `this` (`mov esi, ecx` at `0x120be6c5`, `__thiscall`). `0x41f00000` = `30.0f`.
Decompiler view matches: `param_1[0x10] = 0x41f00000` (`+0x40`) and `param_1[0xd] = 2`
(`+0x34`).

## 2. Static Client — per-frame path writes cells only, reads mode/height

The host-driven per-frame entry is `FUN_120bdb84` (RVA `0xbdb84`, called with the manager
as `this`), which writes **only** the listener cells and then updates the listener:

```
120bdb93:   mov dword ptr [ebp + 0x38], eax   ; cell x
120bdb96:   mov dword ptr [ebp + 0x3c], edx   ; cell y
120bdb9b:   call 0x120bcd1c                   ; listener update
```

Listener update `FUN_120bcd1c` (RVA `0xbcd1c`, `decompiled.c:123234-123349`) **reads**
`[this+0x34]` and `[this+0x40]` and never stores them:

- `iVar9 = *(int *)(param_1 + 0x34)`; `if (-1 < iVar9)`:
  - `iVar9 < 2` (mode 0/1): fixed defaults `+0x4C=1.5f`, front `+0x50=(0,-1,0)`,
    top `+0x5C=(0,0,1)` (`decompiled.c:123253-123267`).
  - `iVar9 == 2`: `*(float*)(this+0x4c) = *(float*)(this+0x40)` and front
    `+0x50=(0,0,-1)`, top `+0x5C=(0,-1,0)` (`decompiled.c:123268-123282`).
- Cells are copied to listener `+0x44/+0x48` and `DARE_Set3DPosition/Apply3D` is called
  (`decompiled.c:123284-123287`).

So mode 2 selects `listener_z = [+0x40]`; `+0x40` is a pure read at runtime.

## 3. Static Client — exhaustive writer search

A scan of every write assignment to `+0x34` / `+0x40` in `decompiled.c` (both
`*(...+ 0x34) =` and `*(...+ 0x40) =`, plus `param_1[0xd]`/`param_1[0x10]` array form in the
constructor) found no write whose base is the audio manager other than the constructor
(`FUN_120be6c4`, §1). Every reference to `DAT_12110f14` was enumerated:

| decompiled.c | code | role |
|---|---|---|
| 46296 | `FUN_120bdb84(DAT_12110f14, ...)` | per-frame cells (§2) |
| 46620/46626/46630 | `FUN_120be250`, `FUN_120be348` | enable/disable manager, no field 0x34/0x40 write |
| 126607-126644 | music/ambience controller `FUN_120c1458` | configures manager, no field write |
| 128920 | `FUN_120be348` | same |
| 131627/132013/132098 | init/`GetClientAPI` | construction/exposure (§4) |
| 132609-132611 | shutdown | `DAT_12110f14 = 0` |

None assigns `+0x34` or `+0x40`.

The manager vtable `PTR_LAB_12131e70` (read from `Client.dll` `.data1`, file offset
`0x116E70`) contains:

```
vtable[0] = 0x120BDBC0   ; SENV block reader (host BLK_SENV entry)
vtable[1] = 0x120BE598   ; destructor / teardown
vtable[2] = 0x120BE798
```

`FUN_120bdbc0` (the only code the host can invoke on the manager for gameplay) fills the
sound-record array (`+0x04` pointer, `+0x08` count, stride `0x3c`, record fields
`+0x0c/+0x10/+0x14/.../+0x34/+0x38`). A full disassembly scan of `0x120bdbc0-0x120be250`
for `[ebp+0x34]` / `[ebp+0x40]` / `[ebp+0x38]` / `[ebp+0x3c]` writes returned **none**
(`ebp` = manager). Numeric `+0x34`/`+0x40` offsets in this function belong to record
entries, not the manager.

## 4. Static host — manager pointer is exposed but never written

`GoldenLand.exe` imports no game DLL statically (only `KERNEL32`, `USER32`, `ADVAPI32`,
`DINPUT`, `WS2_32`). It loads both modules dynamically:

- `FUN_0042c624` (VA `0x42c624`): `LoadLibraryA` for Server/Client, then
  `GetProcAddress(..., "GetServerAPI")` and `GetProcAddress(..., "GetClientAPI")`
  (`0x42c684-0x42c695`, string `"GetClientAPI"` at `0x00485698`).
- `0x42c6a3`: `push 0x46d840` (output struct) / `push 0x46c200` (input) /
  `call [0x46c2e0]` = `GetClientAPI(param_1=0x46c200, param_2=0x46d840)`.

`GetClientAPI` (Client RVA `0xca88c`, the only export) copies the audio-manager pointer into
output slot 9:

```
120caa9a:   mov eax, dword ptr [0x12110f14]   ; audio manager = DAT_12110f14
120caaa8:   mov dword ptr [ebx + 0x24], eax   ; param_2[9] = manager
```

`ebx` = `param_2`; output base `0x46d840` + `0x24` = **`0x46d864`** = host's manager pointer
(this is the same `[0x46D864]` the P8-5 audit calls the runtime receiver for `BLK_SENV`).
Decompiler view: `param_2[9] = DAT_12110f14` (`decompiled.c:132013-132017`).

Ghidra `getReferencesTo(0x46d864)` returns exactly three uses:

| from | function | action |
|---|---|---|
| `0x426214` | `FUN_004260e4` | `(**(code**)(*[0x46d864]+4))()` = vtable[1] destructor |
| `0x4272be` | `FUN_00426490` | `(**(code**)(*[0x46d864]))()` = vtable[0] SENV reader |
| `0x42c8e4` | `FUN_0042c870` | shutdown: `[0x46d864] = 0` |

No host code writes `[manager+0x34]` or `[manager+0x40]`; the pointer is only used as a
`__thiscall`/virtual-call receiver. (Host cannot reach the static Client global any other
way, and no other global holds the manager pointer.)

## 5. Live sampling (`--audio-scan`, read-only)

Game: `GoldenLand.exe` PID 18352, level `l1_1`, 4 SENV records, manager `0x3ec39c0`.
All samples: `camera_mode=2`, `listener_pos.z=30`, `listener_front=(0,0,-1)`,
`listener_top=(0,-1,0)`.

| capture | local time | `listener_cells` | `camera_mode` | `+0x40` (z) | `timer_now` |
|---|---|---|---|---|---|
| `audio-mode-check.txt` | 2026-12-11 09:09:02 | 68,55 | 2 | 30 | 1543188 |
| `p8b12-mode-a.txt` | 2026-12-11 10:14:20 | 67,92 | 2 | 30 | 5461469 |
| `p8b12-mode-b.txt` | 2026-12-11 10:14:41 | 67,92 | 2 | 30 | 5482486 |
| `p8b12-mode-c.txt` | 2026-12-11 10:15:23 | 67,92 | 2 | 30 | 5524450 |
| historical oracle (2026-12-10, same level) | 2026-12-10 | 69,69 | 2 | 30 | 35286116 |

Result: three distinct camera positions (`69,69`; `68,55`; `67,92`) all show `mode=2`,
`z=30`. During this session the camera was static at `67,92` (the agent cannot drive input),
but `timer_now` advanced across A/B/C, so the process was live. Camera movement changes only
the cell reads `+0x38/+0x3C` (matching §2), not `+0x34/+0x40`.

Read-only tool note: `SeDebugPrivilege is not available; read may still work` — reads
succeeded (`exit=0`) in all runs; the game was not stopped.

## 6. `+0x40` behavior

`+0x40` is the float `30.0f` set once by the constructor. It is read only when
`camera_mode == 2`, where it becomes the listener z coordinate (`+0x4C = [+0x40]`). Modes
0/1 ignore it and use the fixed `1.5f`. It is constant in every observed state; no code
writes it after construction.

## 7. Verdict and fallback decision

- **`+0x34` (camera mode):** constructor default `2`; no dynamic writer in `Client.dll` or
  `GoldenLand.exe`. **Mode 2 is the proven default.**
- **`+0x40` (mode-2 height):** constructor default `30.0f`; no dynamic writer. Constant.
- **Dynamic switching:** **unverified** (and not found statically). No trigger can be
  documented because none exists in the inspected binaries.
- **Task 3 decision:** use mode 2 — `listener z=30.0f`, `front=(0,0,-1)`, `top=(0,-1,0)`,
  `front`/`top` basis as in §2. Keep the `--camera-mode 0|1|2` override for tests only.

Residual uncertainty: static search could miss a writer that aliases the manager pointer
without referencing `DAT_12110f14`; however the host is the only external caller, it holds
the pointer only at `[0x46d864]`, and all three uses are virtual calls with no field store.
A future falsification would need a write watchpoint on `+0x34/+0x40` while changing views
on a level whose camera is not mode 2; that requires write access (not permitted here) or
user-driven view changes, so it is recorded as unverified rather than guessed.

## 8. Commands (gate)

```powershell
# hashes / image bases
Get-FileHash 'I:\Games\Златогорье-2\Client.dll' -Algorithm SHA256
Get-FileHash 'I:\Games\Златогорье-2\GoldenLand.exe' -Algorithm SHA256
& $od -p 'I:\Games\Златогорье-2\GoldenLand.exe' | Select-String ImageBase

# Client ctor + fields
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120be6c4 --stop-address=0x120be768 'I:\Games\Златогорье-2\Client.dll'

# per-frame cells (no mode/height write) + SENV reader (no manager field write)
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bdb84 --stop-address=0x120bdbbe 'I:\Games\Златогорье-2\Client.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bdbc0 --stop-address=0x120be250 'I:\Games\Златогорье-2\Client.dll'

# manager pointer exposure (GetClientAPI slot 9 = +0x24)
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120ca88c --stop-address=0x120caac0 'I:\Games\Златогорье-2\Client.dll'

# host: dynamic load + GetClientAPI call + 3 xrefs to [0x46d864]
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x42c624 --stop-address=0x42c800 'I:\Games\Златогорье-2\GoldenLand.exe'
# Ghidra: FindStrings "GetClientAPI"; Xrefs 0x485698; Xrefs 0x46d864;
#         DecompileAt FUN_0042c624 / FUN_004260e4 / FUN_00426490 / FUN_0042c870

# live (read-only), 3+ states
.\tools\live\gl_live_capture.exe --audio-scan --pid 18352 --out "$env:TEMP\p8b12-mode-a.txt" --timeout 60
.\tools\live\gl_live_capture.exe --audio-scan --pid 18352 --out "$env:TEMP\p8b12-mode-b.txt" --timeout 60
.\tools\live\gl_live_capture.exe --audio-scan --pid 18352 --out "$env:TEMP\p8b12-mode-c.txt" --timeout 60
```

Observed at `manager=0x3ec39c0`, `camera_mode=2`, `listener_pos=(x,y,30)` in every capture.
