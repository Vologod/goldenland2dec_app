# Live specials capture (Phase 1b2b2d Task 4)

Read-only, user-assisted capture of the original 32-bit `GoldenLand.exe`. The tool
attaches with `DebugActiveProcess` only to install hardware execute breakpoints, then
detaches and reads NPC main containers with `PROCESS_VM_READ`. It never calls
`WriteProcessMemory`, creates remote threads, patches code, injects a module, or touches
DRM. The port never launches or modifies the original.

The capture file is consumed by `tests/game/test_special_gates.cpp` through
`GL_SPECIALS_LIVE`.

## Build

The tool is deliberately not part of the 64-bit CMake build. Build it with the bundled
i686 toolchain:

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/gl_live_capture.cpp `
    -o tools/live/gl_live_capture.exe -lpsapi -lshell32
```

The resulting `tools/live/gl_live_capture.exe` is ignored by `.gitignore` and is not
committed. `-lpsapi` is kept for compatibility with the documented toolchain command;
the current implementation uses Toolhelp module/thread enumeration and `shell32` for
`CommandLineToArgvW`.

Smoke check:

```powershell
.\tools\live\gl_live_capture.exe --help
```

## Run

1. Start the original 32-bit game and leave it in the main menu. Find the PID:

   ```powershell
   Get-Process GoldenLand | Select-Object Id,ProcessName
   ```

2. Start the capture **before loading the level**, then load the level in the game. The
   tool arms all current threads (and new threads) with hardware execute breakpoints:

   ```powershell
   .\tools\live\gl_live_capture.exe `
       --pid 12345 --level l1_1 --loot-level 1 `
       --out .\special-l1_1.txt
   ```

   Optional arguments: `--timeout <sec>` (default 120), `--server <dll>` (default
   `Server.dll`; a full path is accepted) and `--trace-calls <ms>` (keep logging NPC
   spawn calls for `<ms>` after attach). The capture tool must be 32-bit to debug the
   32-bit game. `SeDebugPrivilege` is requested; without it, attach may still work for a
   same-user process, otherwise run from an elevated shell.

   `--scan-only` attaches without installing breakpoints, polls the already loaded level
   until the person/item/mod counts are stable, prints up to 20 `person/item/count/mods`
   rows, and exits 0 when the scan is complete with at least one person, otherwise 4. It
   never writes an oracle capture.

3. When the first NPC generation draw is hit, the tool records the CRT `_rand` state and
   the live x87 control word; on the second draw it validates the LCG step
   (`state2 == state1 * 0x343FD + 0x269EC3`), detaches, waits for the level containers to
   settle, scans every `EF_PERSON` main container, and writes the capture. With
   `--trace-calls <ms>` it keeps logging NPC spawn calls instead of detaching at the
   second draw, until the trace window elapses. Without a level load within the timeout
   it detaches, scans what is available, and exits non-zero with a `.partial` diagnostic
   file (it never fabricates a valid capture).

4. Run the live gates:

   ```powershell
   $env:GL_SPECIALS_LIVE = "I:\path\to\special-l1_1.txt"
   build\bin\gl_game_tests.exe --test-case="*special*gate*" --success
   ```

   The FPU-CW gate takes either a single value or a file with `generation=` and `price=`
   keys:

   ```powershell
   $env:GL_SPECIALS_FPU_CW = "0x007F"
   ```

   The capture file contains `# fpu_cw=0x.... source=first-draw` and
   `# fpu_cw=0x.... source=scan-time` comment lines. The client-side price CW is
   captured separately with `--price-cw` (see below). Combine the two into one file
   for `GL_SPECIALS_FPU_CW`:

   ```text
   generation=0x007f
   price=0x007f
   ```

   ```powershell
   $env:GL_SPECIALS_FPU_CW = "I:\path\to\fpu-cw.txt"
   ```

## Price control word capture (`--price-cw`)

`FUN_1206E8D0` in `Client.dll` (RVA `0x6e8d0`) is the price/trade call. The
function temporarily forces RC=truncate for its final `fistp` and then restores
the ambient control word, so the **ambient** CW at function entry is what the
port must reproduce. This mode arms a single hardware execute breakpoint at
`Client.dll base + 0x6e8d0`, waits for the first hit, reads
`CONTEXT.FloatSave.ControlWord`, and writes one line plus a provenance comment.

1. Put the original game near a trader or with an inventory open; do not open the
   price/trade action yet.
2. Find the PID as above.
3. Start the capture, then open the price/trade action in the game:

   ```powershell
   .\tools\live\gl_live_capture.exe --price-cw --pid 12345 --out .\price-cw.txt
   ```

   Optional: `--client <dll>` (default `Client.dll`, full path accepted) and
   `--timeout <sec>` (default 120).

4. The output file contains:

   ```text
   price=0x007f
   # source=client-price
   ```

   The expected value is `0x007f` (PC=24, RC=nearest), matching the generation CW.
   Exit codes: 0 captured, 2 module/attach error, 3 timeout, 5 write error, 6 the
   game exited first. This mode does not scan containers and does not require
   `--level` or `--loot-level`.

To combine for `GL_SPECIALS_FPU_CW`, write one file with both keys (append the
`price=` line and drop/keep the comment):

```text
generation=0x007f
price=0x007f
```

The `generation=` value comes from the level capture (`source=generation-entry`)
or from a separate generation capture; the `price=` value comes from this mode.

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
  and one `sound=id|timer|path_ptr|x|y|z|radius|vol_a|vol_b|min|max|a|b|c|d`
  row per record. `path_ptr` is the heap path buffer pointer read from record
  `+0x08` (not a timer). `# warning=` rows explain unreadable fields.
- Exit codes: 0 capture written, 2 module/process error, 3 timeout/incomplete,
  5 write error.

## Process peek (`--peek`)

Read-only hex dump of any address in the running 32-bit game. Used to inspect
runtime-populated data (for example the parser vtable at `[0x46D864]`) without a
debugger or breakpoints.

```powershell
# module + RVA (base resolved from the target module list, ASLR-safe)
.\tools\live\gl_live_capture.exe --peek --pid <pid> `
    --peek-module GoldenLand.exe --peek-rva 0x6d864 [--peek-count 64]

# absolute virtual address
.\tools\live\gl_live_capture.exe --peek --pid <pid> --peek-va 0x120683a8 [--peek-count 64]
```

- Uses only `OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_INFORMATION)` and
  `ReadProcessMemory`. It never attaches a debugger, writes memory, creates
  threads, injects, patches code, or touches DRM.
- `--peek-module` (name or full path) and `--peek-rva` are used together; the printed
  module base plus the RVA is the read address. `--peek-va` reads an absolute address
  and cannot be combined with the module/RVA form.
- `--peek-count <n>` is the number of bytes to read, `1..4096` (default 64). The dump
  prints 16 bytes per row as hex plus an ASCII column.
- Exit codes: 0 bytes read, 1 usage error, 2 `OpenProcess`/module/`ReadProcessMemory`
  error.

## EAX property-support probe (`eax_probe`)

Read-only capability probe for the P8-B7 EAX no-op/active decision. It creates its
**own** `IDirectSound8` and a secondary 3D buffer (`DSBCAPS_CTRL3D|DSBCAPS_STATIC`),
asks for `IID_IDirectSound3DBuffer` and `IID_IKsPropertySet`, and calls
`QuerySupport` for the DARE EAX property sets. It does not attach to the game, read
game memory, write to another process, inject code, or bypass DRM. It only reads the
two property-set GUIDs at `dare.dll` RVA `0x24290`/`0x242a0` from the module it loads.

It deliberately mirrors the DARE object graph (secondary `CreateSoundBuffer` → QI
`IDirectSound3DBuffer` → QI `IKsPropertySet`; see `docs/research/p8b7-eax.md`
§DARE). The tool must be 32-bit so the 32-bit `dare.dll` can be loaded and the raw
GUID bytes read at those RVAs.

Build with the bundled i686 toolchain (the tool is not part of the 64-bit CMake
build):

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/eax_probe.cpp `
    -o tools/live/eax_probe.exe -ldsound -lole32
```

Run it with `dare.dll` on the DLL search path (run from the game directory, or copy
`dare.dll` into a temp directory — do not commit `dare.dll`). Use the absolute
exe path with the game directory as the working directory:

```powershell
Push-Location 'I:\Games\Златогорье-2'
I:\goldenland2dec\tools\live\eax_probe.exe
Pop-Location
```

Output: one `QueryInterface(...) hr=` line per interface and six
`guid<1|2> id=<id> hr=<hr> support=<mask> set=<0|1> get=<0|1>` lines for the DARE
property IDs (GUID1: `1`, `0xB`, `2`, `5`, `6`; GUID2: `4`). `support` is the raw
`KSPROPERTY_SUPPORT_*` mask; `set`/`get` decode
`KSPROPERTY_SUPPORT_SET` (bit 1) and `KSPROPERTY_SUPPORT_GET` (bit 0).
`hr=0x80004001` is `E_NOTIMPL` (the driver does not implement the property set).

Interpretation (P8-B7): if `QueryInterface(IKsPropertySet)` fails, or every
relevant `set` flag is `0`, DirectSound does not accept the DARE EAX property
sets, so the original EAX path is a no-op on that system (outcome A). If `set=1`,
EAX can be applied (outcomes B/C) and reverb needs a separate spec. If the probe
cannot create a device or buffer it prints the failure and exits `2`; that is
`unverified`, not a no-op claim.

The built `tools/live/eax_probe.exe` is a local artifact and is not committed.

## Speaker-config probe (`speaker_probe`)

Read-only probe for the P8-B5 DS3D speaker-geometry decision. It loads `dare.dll`
with `LoadLibraryA`, calls `_DARE_Init@16`, then `_DARE_GetSpeakerConfig@4`, and prints
the DARE speaker enum. It does not attach to the game, read game memory, write to
another process, inject code, or bypass DRM; it only initializes its own
DARE/DirectSound audio.

`_DARE_GetSpeakerConfig@4` returns a **DARE enum** (`0..9`, `0xFFFFFFFF` = unknown),
not a raw `DSSPEAKER` DWORD: Task 1 disassembly shows `mov dword ptr [esi],8` etc.
The probe decodes the DARE enum (0 headphone, 1 5.1, 2 mono, 3 quad, 4 surround,
5 stereo, 6 stereo+min, 7 stereo+narrow, 8 stereo+wide, 9 stereo+max).

Build with the bundled i686 toolchain (the tool is not part of the 64-bit CMake
build):

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/speaker_probe.cpp `
    -o tools/live/speaker_probe.exe
```

Run from the game directory so `dare.dll` is on the search path (absolute exe path;
do not commit `dare.dll`):

```powershell
Push-Location 'I:\Games\Златогорье-2'
I:\goldenland2dec\tools\live\speaker_probe.exe
Pop-Location
```

Output is one line, e.g.
`speaker_config=0x00000008 dare_enum=8 config=stereo geometry=wide`. Exit codes: 0
recognized config, 2 load/export error, 3 `DARE_Init`/`GetSpeakerConfig` failure, 4
unknown enum. The built `tools/live/speaker_probe.exe` is a local artifact and is not
committed.

## What it captures

- Server module base from the process module list (ASLR-safe).
- DR0 at `Server.dll!FUN_1404b1c0` (RVA `0x4b1c0`), the NPC SEF spawn entry.
- DR1 at the `_rand` pre-draw instruction (RVA `0x6c0a4`, `mov ecx,[eax+0x14]`). At this
  point `EAX` is the CRT per-thread pointer and `*(u32*)(EAX+0x14)` is the state **before**
  the first draw; the thread context supplies `FloatSave.ControlWord`.
- DR1 stays armed after the first draw so the second draw can be validated against the
  CRT `_rand` LCG step (`state2 == state1 * 0x343FD + 0x269EC3`); `# rng_second` and
  `check=ok|fail|unavailable` record that result.
- With `--trace-calls <ms>` every DR0 hit is logged and appended to the capture as
  `# call=<n> tid=<tid> hot=<id> main=<id> inv=<name> draws=<M>`, where `hot`/`main` come
  from `[esp+4]`/`[esp+8]` and `inv` from the cp1251 C string at `[esp+0xc]`
  (`__thiscall` entry). `# calls=<n>` precedes them. Without the flag, DR0 is cleared on
  the first hit. In trace mode DR0 stays armed, so after each hit the tool sets the
  thread resume flag (RF, `EFLAGS` bit 16) to skip the breakpointed instruction and let
  the next real `FUN_1404b1c0` call trap normally; without RF the CPU would re-trigger
  the same instruction forever.
- In trace mode DR1 also stays armed for the whole trace window: every DR1 hit counts as
  one `_rand` draw on the current NPC call (`draws=<M>`) and records the wrapper return
  address (`ret`, read from `[esp]` at the pre-draw site), the wrapper's own caller
  (`caller`), and the pre-draw state, up to `kMaxDrawTrace` draws per call. `ret` selects
  the caller frame offset because the wrappers have different frames:
  `ret == server.base + 0x6200` (int `range`) reads the caller at `[esp+0x30]`, while
  `ret == server.base + 0x6269` (float range) or `server.base + 0x62b7` (`coin`) reads it
  at `[esp+0xc]`. Unknown wrappers leave `caller=0x00000000`. Each DR1 hit sets RF like
  DR0. The first hit still captures `rng_state`, the second still performs the LCG check,
  and later hits are counted only. Per-draw rows are
  `# draw=<call> <k> ret=0x........ caller=0x........ state=0x........`; `caller` is the
  address to use when locating the extra RNG consumers (the `ret` values alone only
  identify the CRT `_rand` wrappers). `draws=<M>` counts every draw while `# draw=` rows
  are capped at `kMaxDrawTrace` (4096) per call, so the example above has `draws=2` and
  two rows. `# draw=` is diagnostic provenance, not oracle data.
- After detach: `DAT_14088dc4` level manager, the level entity array at `+0x2564`, a
  used-bitmap **pointer** at `+0x2568` (dereferenced to the bitmap), count at `+0x256c`;
  `EF_PERSON` is `(entity+0x14 & 0x3e) == 2`. The person name is the C string at
  `entity+0x4c`; the main container id is at `entity+0x10`. Live `loot_level` is
  `*(u32*)(level+0x26c4) + 1` when readable, otherwise the `--loot-level` value; the
  source is recorded as `# loot_level_source=memory|cli`.
- `DAT_14088df8` item manager. Containers are resolved through the manager's
  key→value map at `+0x0c` (count at `+0`, entry array at `+4`, stride 8:
  key at `+0`, container pointer at `+4`), matching `FUN_1404bf8c` →
  `FUN_14004f14(manager+0xc)` → `FUN_14004a20`. The old array-index lookup was
  wrong. A container record has `+0x0c` record-id array, `+0x10` slot count,
  `+0x14` used bitmap.
- Item records are still read through the manager record table: pointer array at
  `+0x18`, record count at `+0x1c`, used bitmap at `+0x20`; a container slot's record
  id indexes that array.
- Item record: flags `+0x0c`, uid `+0xa4`, item id `+0xa8`, count `+0xb0`, mod count
  `+0x78`, mod array `+0x7c`. Mod stride is `0x14`: id `+0x00`, value `+0x04`,
  flags `+0x08`.
- Duplicate `EF_PERSON` names are first-wins, matching the port's duplicate handling.
  `Hero` is skipped. Invalid uid/count/item id, out-of-range ids, null records, unused
  bitmap bits, null mod arrays, and unreadable mods are skipped with warnings; the tool
  does not crash and does not silently emit invalid rows.

## Capture format

```
# gl-specials-live-capture v2
# source=gl_live_capture read-only
# server_base=0x10000000
# rng_second=0x1234yyyy check=ok
# calls=1
# call=1 tid=1234 hot=1 main=2 inv=Rat draws=2
# draw=1 1 ret=0x10006200 caller=0x1004b2a0 state=0x12345678
# draw=1 2 ret=0x10006269 caller=0x1004b2a0 state=0x5678abcd
format=gl-specials-live-2
level=l1_1
seed=0
rng_state=0x12345678
loot_level=1
# loot_level_source=memory
# fpu_cw=0x007f source=generation-entry
# fpu_cw=0x007f source=first-draw
# fpu_cw=0x007f source=scan-time
item|L1_2.P404_Sister_Of_Mercy2|8|1|0x204|1
mod|L1_2.P404_Sister_Of_Mercy2|8|1|0x204|25|-1|0x81
```

`# rng_second`/`check` records the second-draw LCG self-check (`unavailable` when no
second draw was seen); `# calls=`/`# call=` record the DR0 call trace from
`--trace-calls` and `# draw=` records the per-call `_rand` draw provenance
(`draws=<M>` is the count for that call; `# draw=` is diagnostics, not oracle data);
`# loot_level_source` says whether `loot_level` came from memory or the
CLI flag. All of these are `#` comments and are ignored by the gate parser. `seed=0` is
provenance metadata only; `rng_state` is authoritative. One `item` row is written per main-container item
(including zero-mod items) and one `mod` row per modifier. Numeric fields accept decimal
or `0x` hex in the parser; the tool writes decimal counts/ids and `0x` flags.

If the RNG state or NPC items are unavailable, the tool writes
`format=gl-specials-live-2-partial` to `<out>.partial` and exits non-zero. The gate
rejects that format, so an incomplete run cannot be mistaken for a real oracle.

## Exit codes

| Code | Meaning |
|---:|---|
| 0 | Valid capture written |
| 1 | Usage or argument error |
| 2 | Module/process/attach error |
| 3 | Timeout or RNG state not captured (partial file) |
| 4 | RNG state captured but no NPC items found (partial file); with `--scan-only`, incomplete scan or zero persons (no file written) |
| 5 | Output write error |
| 6 | Target process exited before capture completed |

## Limitations and caveats

- The tool is 32-bit only, matching the original game. A 64-bit build will not attach to
  the 32-bit target.
- Start the tool before the level load. If the first NPC generation already happened,
  the breakpoints cannot recover the pre-draw CRT state; the tool times out and writes a
  partial diagnostic file. It does not guess a seed.
- The scan starts after `DebugActiveProcessStop` and polls for up to 15 seconds until the
  item/mod count is stable for 500 ms. This gives level generation time to finish; it is
  not a fixed sleep and it is not evidence by itself.
- Only the main container (`entity+0x10`) is captured. The trade container
  (`entity+0x0c`) is out of scope for this oracle.
- Captured rows include inherited ITM prototype effects in the same `+0x78/+0x7c` mod
  array. The gate now compares them: the port copies each ITM effect into the runtime
  mod array as `id=type`, `value=int32(amount)`, `flags`, and sets
  `mod_count = effects.size() + generated` (D-062).
- The live x87 control word is captured at the NPC spawn entry and at the first `_rand`
  pre-draw site, plus a scan-time sample. The client-side `FUN_1206E8D0` price call site
  is captured only by the separate `--price-cw` mode (RVA `0x6e8d0`), which writes
  `price=0x....`; it is not part of the level/oracle capture file.
- `SeDebugPrivilege` may be unavailable in a non-elevated shell. Attach can still work
  for a same-user process, but protected/anti-debug targets may deny it. The tool does
  not bypass DRM; it reports the failure and exits.
- If `DebugActiveProcessStop` fails, the tool reports it and exits; because
  `DebugSetProcessKillOnExit(FALSE)` is set, the target is detached when the tool process
  exits and is not killed.
- A subset of NPCs is still reduced-scope evidence for the oracle. Full parity requires
  all relevant NPC main containers in the capture.

## Static import check

Static inspection on 2026-11-10:

```text
llvm-objdump -p Server.dll Client.dll GoldenLand.exe
```

None of the three binaries imports `_controlfp` or `_control87`. The original does not
program the x87 control word through those CRT entry points; the documented `0x027F`
reference is therefore an extraction-time assumption until a live breakpoint capture
proves it. A live capture has since measured `0x007F` (PC=24) at generation; see D-062.
