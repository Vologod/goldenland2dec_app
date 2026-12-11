# P8-B3 Day/Night Ambience Policy Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Confirm the original's day/night ambience policy (factor, threshold, crossfade, stream-vs-sample, host/Client ownership) and compare it with the port's `Soundscape`.

**Architecture:** Static Client/host analysis, an optional live day/night transition capture, a port comparison, and docs/decision D-131. No production code.

**Tech Stack:** decompiled Client, llvm-objdump, Ghidra (host), live `--audio-scan`/in-game time change, docs.

**Spec:** `docs/specs/2026-12-11-p8b3-daynight-policy-design.md`

## Global Constraints

- Production code NOT changed; docs only.
- If the port deviates, record Outcome B and open a separate task; do not fix here.
- Live is read-only/in-game user-assisted; no writes/injection/DRM.
- Evidence: file/SHA/RVA/tool or live provenance; no guessing.
- Docs UTF-8 no BOM/NUL; commits authorized per task.

---

### Task 1: Static Client/host day-night policy

**Files:**
- Create: `docs/research/p8b3-daynight-policy.md`

**Interfaces:**
- Consumes: Client.dll, GoldenLand.exe.
- Produces: factor/threshold/crossfade/stream evidence for Task 2/3.

- [x] **Step 1: Disassemble the update and listener paths**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$c='I:\Games\Златогорье-2\Client.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bc5a4 --stop-address=0x120bccfb $c
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bcd1c --stop-address=0x120bd02b $c
```

Record the stream-handle fields (`+0x1c/+0x20/+0x24/+0x28/+0x2c/+0x30`),
day/night factor source (`DAT_12110ef8` vtable `+0xc`), the threshold
comparisons, and the crossfade multipliers. Confirm whether the factor is
continuous and how `f` maps to day/night volumes.

- [x] **Step 2: Cross-check the decompiled source**

```powershell
Select-String -Path .local\decomp\client\decompiled.c `
  -Pattern '0x1c|0x20|0x24|0x28|0x2c|0x30|daynight|12110ef8' |
  Select-Object -First 100
```

Record exact lines/functions next to the disassembly.

- [x] **Step 3: Host ownership**

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
Get-FileHash 'I:\Games\Златогорье-2\GoldenLand.exe' -Algorithm SHA256
& $od -p 'I:\Games\Златогорье-2\GoldenLand.exe' | Select-String -Pattern 'ImageBase|GetClientAPI'
```

Determine from SENV/host code whether the host picks dayloop/nightloop or the
Client does by factor. If host code is unresolved, state that and rely on the
Client factor path.

- [x] **Step 4: Write the static section and commit**

Create `docs/research/p8b3-daynight-policy.md` with a table:
`field/function | VA | role | evidence`. Mark unverified items.

```powershell
$p="docs/research/p8b3-daynight-policy.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b|Where-Object{$_ -eq 0}).Count)
git add $p
git commit -m "docs: extract P8-B3 day/night policy"
```

---

### Task 2: Live attempt and port comparison

**Files:**
- Modify: `docs/research/p8b3-daynight-policy.md`

**Interfaces:**
- Consumes: running game (optional), `Soundscape`/tests.
- Produces: A/B/C outcome.

- [x] **Step 1: Attempt a live day/night change (user-assisted)**

If the game supports sleeping/waiting/time change, capture the factor and
active ambient handles/volumes before and after (read-only; no process
writes). If not reproducible, record the exact limitation and skip to the
port comparison; do not fabricate a transition.

Useful existing capture:

```powershell
Get-Process GoldenLand | Select-Object Id,ProcessName
.\tools\live\gl_live_capture.exe --audio-scan --pid <PID> --out "$env:TEMP\p8b3-live.txt" --timeout 60
```

If `--audio-scan` does not expose the factor/stream handles, state that; the
static path remains authoritative and the live row is `unverified`.

- [x] **Step 2: Port comparison**

```powershell
Select-String -Path src\audio\src\soundscape.cpp -Pattern 'set_day_night|day_night|fade|apply|music|ambient'
Select-String -Path tools\glgame\main.cpp -Pattern 'day_night_factor|set_day_night'
Select-String -Path tests\audio\test_soundscape.cpp -Pattern 'day|night|fade|ambient'
```

Record: threshold (`>=0.5`), fade (`gv_sound_fading`, default 300), stream vs
sample, crossfade behavior vs the static evidence.

- [x] **Step 3: Write outcome**

- **A** port matches; **B** port deviates (e.g. hard threshold vs continuous
  crossfade); **C** unverified/ambiguous. Add evidence and any separate task.

- [x] **Step 4: Commit**

```powershell
$p="docs/research/p8b3-daynight-policy.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p)); "nul="+(($b | Where-Object {$_ -eq 0}).Count)
git add $p
git commit -m "docs: compare P8-B3 day/night policy"
```

---

### Task 3: Decision and docs — D-131

**Files:**
- Modify: `docs/DECISIONS.md` (append D-131)
- Modify: `docs/research/parity-audit-p8-2026-12-10.md` (P8-7/B3)
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-11-p8b3-daynight-policy.md` (checkboxes)

- [x] **Step 1: Append D-131**

Outcome A:

```markdown
| D-131 | 2026-12-11 | P8-B3 day/night ambience: the Client updates day/night ambient streams from the continuous `daynight` factor (`DAT_12110ef8` vtable +0xc) with the extracted threshold/crossfade behavior; the host supplies the SENV names; music/ambience are DARE streams. The port's `Soundscape` (threshold 0.5, fade `gv_sound_fading`) matches the verified policy. P8-B3 closed; P8-7 upgraded/covered. No production code change. | Confirms the last P8-7 ambience unknown with static evidence; live day/night transition is optional/unverified. Research `docs/research/p8b3-daynight-policy.md`. |
```

Outcome B: record the deviation and open a separate task (threshold/crossfade/
stream change); keep B3 open.

**Chosen: B** — D-131 records Outcome B (port deviates); see Task 3 report.

- [x] **Step 2: Update audit/matrix/STATUS/PROJECT**

- P8-7/B3 status: closed (A) or open with a task (B/C).
- Recompute P8-13 counts if P8-7 port coverage changes (from rows, not forced).
- Remove B3 from open-gap lists when closed.
- PROJECT P8 row note the result.

- [x] **Step 3: Tick plan and verify encoding**

```powershell
$files=@('docs/research/p8b3-daynight-policy.md',
         'docs/specs/2026-12-11-p8b3-daynight-policy-design.md',
         'docs/research/parity-audit-p8-2026-12-10.md','docs/research/parity-matrix.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-11-p8b3-daynight-policy.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-11-p8b3-daynight-policy.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked `0`.

- [x] **Step 4: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/research/p8b3-daynight-policy.md docs/research/parity-audit-p8-2026-12-10.md \
  docs/research/parity-matrix.md docs/specs/2026-12-11-p8b3-daynight-policy-design.md \
  docs/plans/2026-12-11-p8b3-daynight-policy.md
git commit -m "docs: record P8-B3 day/night result"
```

---

## Self-Review

- Spec §2–3 (evidence/scope) → Tasks 1–2.
- Spec §4 (factor/threshold/crossfade/stream/host/live/port) → Tasks 1–2.
- Spec §5 (A/B/C) → Task 2 and Task 3 D-131.
- Spec §6–7 (deliverables/acceptance) → Task 3.
- No production code; if B, a separate task is created.
- Live is optional and never fabricated.
