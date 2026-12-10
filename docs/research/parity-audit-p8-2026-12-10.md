# Parity audit P8 (audio) — 2026-12-10

Статус: in progress. Метод: static + data + live + port + manual (D-124).
Источники: Client.dll / Server.dll / GoldenLand.exe / dare.dll / dsound.dll.

## 0. Evidence baseline

| файл | SHA-256 | ImageBase | версия/инструмент |
|---|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | llvm-objdump / Ghidra |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | `0x14000000` | llvm-objdump / Ghidra |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` | llvm-objdump |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` | llvm-objdump |
| `dsound.dll` | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `0x51080000` | Ghidra / llvm-objdump |

Примечание: `dsound.dll` отсутствует в каталоге игры; хэш и ImageBase сняты с
`C:\Windows\SysWOW64\dsound.dll` (32-bit). Хэш `GoldenLand.exe` сверен в Task 1.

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
