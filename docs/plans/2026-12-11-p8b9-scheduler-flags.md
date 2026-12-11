# P8-B9 Scheduler Flag Semantics Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Resolve the `+0x34` flag-bit contradiction by separating SENV record flags from DARE sample flags, with instruction-level and live evidence, and close/reopen P8-B9 without changing production code.

**Architecture:** Static decompiler/disassembler analysis of the exact bit tests, a live `l1_1` capture for `c` values, a port comparison, and a docs/decision update (D-127).

**Tech Stack:** llvm-objdump, Ghidra/decompiled Client, live `--audio-scan`, docs.

**Spec:** `docs/specs/2026-12-11-p8b9-scheduler-flags-design.md`

## Global Constraints

- Production code (`src/`, `tools/glgame`) is NOT changed; docs only.
- If the port is wrong, record it and open a separate P1/P2 task; do not fix here.
- Evidence: file/SHA/ImageBase/VA/RVA/tool or live capture; no guessing.
- Manual audible gates stay the user's.
- Docs UTF-8 no BOM/NUL; commits authorized per task.

---

### Task 1: Static bit semantics — separate `+0x34` from DARE sample flags

**Files:**
- Create: `docs/research/p8b9-scheduler-flags.md`

**Interfaces:**
- Consumes: `Client.dll`, decompiled Client.
- Produces: per-bit table with VA/branch/behavior and the structure/base for each check.

- [x] **Step 1: Disassemble the scheduler/listener/play paths**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$client='I:\Games\Златогорье-2\Client.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bc5a4 --stop-address=0x120bccfb $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bcd1c --stop-address=0x120bd02b $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd02c --stop-address=0x120bd652 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd150 --stop-address=0x120bd240 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bceb0 --stop-address=0x120bcf00 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd320 --stop-address=0x120bd360 $client
```

For each check of `+0x34`, record:
- the base register/pointer (manager array + index*`0x3c` vs another object);
- the mask/test instruction and branch target;
- the observed behavior (loop, random interval, day/night, random position,
  2D, VAM/mono).

Explicitly examine the audit’s claims:
`0x120BD19A–0x120BD226` (`0x8` loop?) and `0x120BCEC6`/`0x120BD33C`
(`0x80` 3D attenuation?) to see whether they test the SENV record `+0x34`
or a different structure/sample flag.

- [x] **Step 2: Locate DARE sample flags**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf928 --stop-address=0x120bfb00 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf27c --stop-address=0x120bf340 $client
Select-String -Path .local\decomp\client\decompiled.c -Pattern '0x3c|0x34\)|& 8|& 0x8|& 0x80|0x80\)' |
  Select-Object -First 80
```

Record where `sampleFlags & 0x8` / `& 0x80` occur (audit P8-10 noted
`0x120BF98B test dl,8`) and which object they belong to. This is the likely
source of the P8-8 confusion; prove or refute it.

- [x] **Step 3: Write the bit table**

Create `docs/research/p8b9-scheduler-flags.md` with:

| бит | SENV `+0x34`? | проверка (VA) | поведение | DARE sample flag? |
|---|---|---|---|---|

Expected result unless evidence says otherwise: `0x1` night-only, `0x2`
day-only, `0x4` random position, `0x8` random interval, `0x40` 2D,
`0x80` loop, `0x100` VAM/mono; the audit’s `0x8`-loop/`0x80`-3D lines belong
to a different base (sample flags), not the SENV record.

- [x] **Step 4: Verify encoding and commit**

```powershell
$p="docs/research/p8b9-scheduler-flags.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: resolve P8-B9 scheduler flag bases"
```

---

### Task 2: Live evidence and port comparison

**Files:**
- Modify: `docs/research/p8b9-scheduler-flags.md`

**Interfaces:**
- Consumes: live `l1_1` capture, `src/audio` flags, `tests/audio` real test.
- Produces: A/B/C outcome input.

- [x] **Step 1: Capture current live `c` values**

If `GoldenLand.exe` is running with `l1_1`:

```powershell
.\tools\live\gl_live_capture.exe --audio-scan --pid <PID> --out "$env:TEMP\p8b9-live.txt" --timeout 60
Select-String -Path "$env:TEMP\p8b9-live.txt" -Pattern '^sound='
```

Record `c` for each record (`mech=0x80`, bulk=`0x08` expected). If not
running, use the committed 2026-12-10 capture evidence and say so.

- [x] **Step 2: Compare the port**

```powershell
Select-String -Path src\audio\src\ambience.cpp -Pattern '0x80|0x8|0x40|0x1|0x2|0x100'
Select-String -Path tests\assets\test_audio_real.cpp -Pattern '0x80|0x08|sounds\[0\]|sounds\[1\]'
```

Record whether the port implements `0x80` loop / `0x8` random / other bits
per the corrected table. Do not edit code.

- [x] **Step 3: Write outcome**

Add to the research doc:
- live values/provenance;
- port comparison;
- outcome **A** (audit detail wrong; port correct), **B** (port wrong →
  separate task), or **C** (ambiguous → what is needed).

- [x] **Step 4: Commit**

```powershell
$p="docs/research/p8b9-scheduler-flags.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: compare P8-B9 flags with live and port"
```

---

### Task 3: Decision and docs — D-127, matrix, STATUS, PROJECT

**Files:**
- Modify: `docs/DECISIONS.md` (append D-127)
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-8/B9)
- Modify: `docs/research/parity-matrix.md` (P8-8/B9)
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-11-p8b9-scheduler-flags.md` (checkboxes)

**Interfaces:**
- Consumes: Tasks 1–2.
- Produces: final B9 state.

- [x] **Step 1: Append D-127**

Outcome A:

```markdown
| D-127 | 2026-12-11 | P8-B9 scheduler flags: the P8-audit P8-8 detail conflated the SENV record `+0x34` bits with DARE sample flags; instruction-level analysis shows the record bits are `0x1` night-only, `0x2` day-only, `0x4` random-position, `0x8` random-interval, `0x40` 2D, `0x80` loop, `0x100` VAM/mono (p8c/port), while the audit’s `0x8`-loop/`0x80`-3D lines test a different object. Live `l1_1` (`mech c=0x80`, bulk `c=0x08`) and the port agree. P8-B9 closed; P8-8 upgraded to verified; no code change. | Removes a false contradiction from the parity matrix and confirms the scheduler port semantics. Research `docs/research/p8b9-scheduler-flags.md`. |
```

Outcome B: record the port deviation, keep B9 open with a P1/P2 task, and cite the exact wrong branch.

- [x] **Step 2: Update audit/matrix/STATUS/PROJECT**

- P8-8 detail: correct the flag table and the “0x8 loop / 0x80 3D” claim.
- P8-8 status → `verified` (A) or stays `partial` (B/C).
- B9 row → done (A) or open with new task (B/C).
- PROJECT P8 row note the B9 result.
- Remove the now-closed B9 from open-gap lists.

- [x] **Step 3: Tick plan and verify encoding**

```powershell
$files=@('docs/research/p8b9-scheduler-flags.md','docs/specs/2026-12-11-p8b9-scheduler-flags-design.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-11-p8b9-scheduler-flags.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b9-scheduler-flags.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 4: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/p8b9-scheduler-flags.md docs/research/parity-audit-p8-2026-12-10.md \
  docs/research/parity-matrix.md docs/specs/2026-12-11-p8b9-scheduler-flags-design.md \
  docs/plans/2026-12-11-p8b9-scheduler-flags.md
git commit -m "docs: record P8-B9 flag resolution"
```

---

## Self-Review

- Spec §2–3 (contradiction/scope) → Tasks 1–2.
- Spec §4 (per-bit gates, SENV vs DARE separation) → Task 1.
- Spec §5 (outcome A/B/C) → Task 2 and Task 3 D-127.
- Spec §6–7 (deliverables/acceptance) → Task 3.
- No production code changes; if B, a separate task is created, not fixed here.
- Types/commands are concrete; docs-only plan.
