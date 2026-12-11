# P8-B14 Mech Interval Runtime Mutation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Explain `mech +0x2C` (`a`) changing from 25 (SENV/prior live) to 0 (current live), prove whether it is host initialization or runtime mutation, and confirm whether the loop port behavior is correct.

**Architecture:** Static writer search in Client/host, a repeated read-only live timeline of manager records, a port comparison, and docs/decision D-128. No production code.

**Tech Stack:** decompiled Client, llvm-objdump, Ghidra (GoldenLand.exe), `gl_live_capture --audio-scan`, docs.

**Spec:** `docs/specs/2026-12-11-p8b14-mech-interval-design.md`

## Global Constraints

- Production code (`src/`, `tools/glgame`) NOT changed; docs only.
- Live is read-only `--audio-scan`; no WriteProcessMemory/injection/DRM.
- If the port is wrong, record it and open a separate task; do not fix here.
- Evidence: file/SHA/ImageBase/VA/RVA/tool or live capture; no guessing.
- Docs UTF-8 no BOM/NUL; commits authorized per task.

---

### Task 1: Static writers of record `+0x2C`/`+0x30`

**Files:**
- Create: `docs/research/p8b14-mech-interval.md`

**Interfaces:**
- Consumes: `Client.dll`, `GoldenLand.exe`, decompiled Client.
- Produces: writer/initializer evidence for Task 2/3.

- [x] **Step 1: Client writes**

```powershell
$d=".local\decomp\client\decompiled.c"
Select-String -Path $d -Pattern '\+ 0x2c\) =|\+ 0x30\) =|\+ 0x2c\] =|\+ 0x30\] =' |
  ForEach-Object { $_.LineNumber.ToString()+": "+$_.Line.Trim() }
```

For every hit, record the base expression (manager record `[manager+4]+i*0x3c`
vs another object), function/RVA, and condition. Then confirm the flag tests
`c&0x80`/`c&0x8` near the write with objdump if needed.

- [x] **Step 2: Host writes/init**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
Get-FileHash 'I:\Games\Златогорье-2\GoldenLand.exe' -Algorithm SHA256
& $od -p 'I:\Games\Златогорье-2\GoldenLand.exe' | Select-String -Pattern 'ImageBase|GetClientAPI'
```

Import `GoldenLand.exe` into Ghidra (reuse the scripts/workflow from
`docs/plans/2026-12-10-p8d-ds3d-distance-pan.md` Task 1) and search for writes
to record `+0x2C`/`+0x30` after SENV parsing. Record RVAs/conditions or mark
unresolved.

- [x] **Step 3: Write the static section and commit**

Note whether the only writes are host fill (e.g., `a=25`) or any Client/runtime
zeroing for `c&0x80`. If unresolved, say exactly what was searched.

```powershell
$p="docs/research/p8b14-mech-interval.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: search P8-B14 interval writers"
```

---

### Task 2: Live timeline and port comparison

**Files:**
- Modify: `docs/research/p8b14-mech-interval.md`

**Interfaces:**
- Consumes: running `GoldenLand.exe`, `/tools/live/gl_live_capture.exe`, `src/audio`.
- Produces: transition evidence and A/B/C outcome input.

- [x] **Step 1: Capture a repeated timeline**

```powershell
Get-Process GoldenLand | Select-Object Id,ProcessName
$pidToUse = (Get-Process GoldenLand | Select-Object -First 1).Id
for ($i = 0; $i -lt 10; $i++) {
  .\tools\live\gl_live_capture.exe --audio-scan --pid $pidToUse `
    --out "$env:TEMP\p8b14-$i.txt" --timeout 10
  Start-Sleep -Seconds 1
}
Select-String -Path "$env:TEMP\p8b14-*.txt" -Pattern '^sound=' |
  ForEach-Object { $_.Filename + ": " + $_.Line }
```

Record for mech (`id 0xFFFF0003`) and bulk (`0xFFFF0004`): `a,b,c,timer +0x04`
at each sample with timestamp. If needed, ask the user to reload `l1_1` and
repeat; the tool does not change.

- [x] **Step 2: Port comparison**

```powershell
Select-String -Path src\audio\src\ambience.cpp -Pattern '0x80|0x8|interval_min|interval_span|a |b '
Select-String -Path tests\assets\test_audio_real.cpp -Pattern '0x80|0x08|25|40|14|43'
```

Compare the original vs port loop/one-shot interval use (live bulk `a=14/12`
as control). **Superseded by Task 2 Outcome B:** the plan expected loop to
ignore the interval, but the port uses raw `a` as `interval_min_ms` for loop
(`c&0x80`); that deviation is recorded as P8-B16. Do not edit code.

- [x] **Step 3: Write outcome**

Add the timeline table/provenance and the outcome:
- **A** runtime/host zeroing for loop; port loop behavior correct;
- **B** port wrong (loop uses interval or mech one-shot) → separate task;
- **C** transition not observable/unverified.

- [x] **Step 4: Commit**

```powershell
$p="docs/research/p8b14-mech-interval.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: capture P8-B14 interval timeline"
```

---

### Task 3: Decision and docs — D-128, audit, matrix, STATUS, PROJECT

**Files:**
- Modify: `docs/DECISIONS.md` (append D-128)
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-8/P8-14/B14)
- Modify: `docs/research/parity-matrix.md` (B14/P8-8 evidence)
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-11-p8b14-mech-interval.md` (checkboxes)

**Interfaces:**
- Consumes: Tasks 1–2.
- Produces: final B14 state.

- [x] **Step 1: Append D-128**

Outcome A:

```markdown
| D-128 | 2026-12-11 | P8-B14 mech interval `+0x2C`: SENV/prior live recorded `a=25`, current live shows `a=0` for the loop record (`c=0x80`) while bulk (`c=0x08`) keeps `a=14/12`. Static/live evidence shows the value is host-initialized/runtime-zeroed for the loop record and the loop path does not use the interval; the port's loop (`c&0x80`) ignores `a/b` and bulk uses them, matching the original. B14 closed; no code change. | Removes a false scheduler discrepancy; confirms loop/one-shot flag semantics (P8-B9) and port parity. Research `docs/research/p8b14-mech-interval.md`. |
```

Outcome B: record the port deviation, keep B14 open with a separate P1/P2 task.
Outcome C: keep partial/unverified, record what is needed.

- [x] **Step 2: Update audit/matrix/STATUS/PROJECT**

- Audit P8-8/P8-14 references to B14: replace the open “runtime mutation?” note with the outcome.
- Matrix P8-8 evidence and P8-13 backlog: B14 done or open with the new task.
- STATUS current block → completed research; backlog B14 → done/open.
- PROJECT P8 row note the B14 result.
- Remove B14 from open-gap lists when closed.

- [x] **Step 3: Tick plan and verify encoding**

```powershell
$files=@('docs/research/p8b14-mech-interval.md',
         'docs/specs/2026-12-11-p8b14-mech-interval-design.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-11-p8b14-mech-interval.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b14-mech-interval.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 4: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/p8b14-mech-interval.md docs/research/parity-audit-p8-2026-12-10.md \
  docs/research/parity-matrix.md docs/specs/2026-12-11-p8b14-mech-interval-design.md \
  docs/plans/2026-12-11-p8b14-mech-interval.md
git commit -m "docs: record P8-B14 interval resolution"
```

---

## Self-Review

- Spec §2–3 (evidence/scope) → Tasks 1–2.
- Spec §4 (static writers, live timeline, port comparison) → Tasks 1–2.
- Spec §5 (A/B/C) → Task 2 and Task 3 D-128.
- Spec §6–7 (deliverables/acceptance) → Task 3.
- No production code; if B, a separate task is created, not fixed here.
- Commands are concrete; docs-only plan.
