# P8 P3 residual package — research

Дата: 2026-12-12. Спека: `docs/specs/2026-12-12-p8-p3-residuals-design.md`.

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` |
| `dsound.dll` (`C:\Windows\SysWOW64`) | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `0x51080000` |

Инструменты: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`,
`llvm-objdump -p/-s/-h`, `llvm-strings -t x`, `Get-FileHash`; PE-таблица импорта
разобрана побайтно (RVA→file offset по секциям). `RVA = VA − ImageBase`.

## B4 — MusicHandleEvents

### Идентификация импорта и thunk

- `llvm-objdump -p Client.dll`: `_DARE_MusicHandleEvents@0` из `Dare.dll`
  (номер записи 46).
- PE IAT: дескриптор `Dare.dll` — `OriginalFirstThunk = 0x000F6298`,
  `FirstThunk = 0x000F501C`. INT idx 0 → IAT VA `0x120F501C` =
  `_DARE_MusicHandleEvents@0` (все 31 Dare-слота перечислены в §B4-k).
- Thunk `0x120D250C`: `ff 25 1c 50 0f 12  jmp dword ptr [0x120F501C]`.
  Спека указывала `0x120D250E`, но начало инструкции — `0x120D250C`;
  `0x120D250E` — середина опкода `ff 25`, ссылок на `0x120D250E` нет.

### Путь вызова (Outcome B)

Цепочка подтверждена дизассемблером и сырыми байтами:

1. `0x120C99D8` — WndProc: switch по `msg` (`0x3 / 0x10 / 0x20 / 0x24 /
   0x100 / 0x102 / 0x203 / 0x206 / 0x8001`). Устанавливается как оконная
   процедура: `0x12026289: mov dword ptr [ebp+0x4780], 0x120C99D8`.
2. В ветке `msg == 0x8001` (`0x120C99ED: cmp edi,0x8001; je 0x120C9BDA`):

   ```
   120c9bda: 8b 0d 18 0f 11 12   mov  ecx, dword ptr [0x12110f18]
   120c9be0: 85 c9                test ecx, ecx
   120c9be2: 0f 84 99 fe ff ff    je   0x120c9a81
   120c9be8: e8 07 78 ff ff      call 0x120c13f4
   120c9bed: e9 8f fe ff ff      jmp  0x120c9a81
   ```

3. `0x120C13F4` — обёртка (Ghidra: `/* rva=0xc13f4 size=5 callers=0 */`
   `/* thunk: skipped */`): `e9 13 11 01 00  jmp 0x120D250C`.
4. `0x120D250C` → `jmp dword ptr [0x120F501C]` → `DARE_MusicHandleEvents`.

Итог: `DARE_MusicHandleEvents` **вызывается** игрой при оконном сообщении
`0x8001` (`WM_APP+1`) через обёртку `0x120C13F4`. Это не мёртвый импорт.

### Data-ссылки

`objdump -s -j .rdata -j .data -j .data1` по шаблонам `1c 50 0f 12`
(указатель на IAT) и `0c 25 0d 12` (указатель на thunk) — **не найдено**.
Указателей/таблиц/vtable на IAT или thunk нет; вызов идёт только как
`E8 call` → обёртка → `E9 jmp` → `jmp [IAT]`.

### Host / Server

- `GoldenLand.exe` (`objdump -d`): ссылок на `0x120D250E`/`0x120F501C` нет;
  `objdump -p` — импорта `Dare.dll`/`MusicHandleEvents` нет; строк нет.
- `Server.dll` (`llvm-strings -t x`): строк `MusicHandleEvents` нет.
  ⇒ импорт и вызов — только в `Client.dll`.

### B4-k. Калибровка по другим DARE-импортам

Соседние Dare-thunk'и вызываются так же напрямую или через аналогичные
обёртки (это доказывает, что паттерн MusicHandleEvents — нормальный,
а не аномалия):

| thunk | IAT | имя | call-site |
|---|---|---|---|
| `0x120D24E8` | `0x120F5034` | `SampleLoad@24` | `0x120C103D` |
| `0x120D24EE` | `0x120F5030` | `StreamCreateFile@20` | `0x120C116B`, `0x120C1208` |
| `0x120D24F4` | `0x120F502C` | `SetEAXParameters@16` | обёртка `0x120C13A8` |
| `0x120D24FA` | `0x120F5028` | `Set3DFactors@12` | обёртка `0x120C13BC` |
| `0x120D2500` | `0x120F5024` | `Set3DPosition@16` | обёртка `0x120C13D5` |
| `0x120D2506` | `0x120F5020` | `GetInfo@4` | обёртка `0x120C13EC` (из `0x120C9DBD`, тот же WndProc) |
| `0x120D250C` | `0x120F501C` | `MusicHandleEvents@0` | обёртка `0x120C13F4` (из `0x120C9BE8`, тот же WndProc) |

Обёртки `0x120C1398 / 0x120C13B0 / 0x120C13C4 / 0x120C13E8` также имеют
call-site'ы: `0x120BD6B0`, `0x120BD6C1`, `0x120BE387`; `0x120BCD8E`,
`0x120BCDF8`; `0x120BCE2F`; `0x120C9DBD`.

Полная таблица IAT `Dare.dll` (idx → VA → имя), снятая побайтным разбором PE:

```
idx  0 0x120f501c MusicHandleEvents    idx 16 0x120f505c StreamPlay
idx  1 0x120f5020 GetInfo              idx 17 0x120f5060 SamplePlayEx
idx  2 0x120f5024 Set3DPosition        idx 18 0x120f5064 SamplePlay3DEx
idx  3 0x120f5028 Set3DFactors         idx 19 0x120f5068 SampleGetInfo
idx  4 0x120f502c SetEAXParameters     idx 20 0x120f506c ChannelStop
idx  5 0x120f5030 StreamCreateFile     idx 21 0x120f5070 CDInit
idx  6 0x120f5034 SampleLoad           idx 22 0x120f5074 ChannelSetAttributes
idx  7 0x120f5038 SampleFree           idx 23 0x120f5078 ChannelGetAttributes
idx  8 0x120f503c Start                idx 24 0x120f507c ChannelIsActive
idx  9 0x120f5040 Init                 idx 25 0x120f5080 ChannelSetEAXMix
idx 10 0x120f5044 Free                 idx 26 0x120f5084 ChannelSet3DPosition
idx 11 0x120f5048 Stop                 idx 27 0x120f5088 Apply3D
idx 12 0x120f504c CDFree               idx 28 0x120f508c ChannelSet3DAttributes
idx 13 0x120f5050 MusicFree            idx 29 0x120f5090 SampleSetVAMParams
idx 14 0x120f5054 MusicStop            idx 30 0x120f5094 StreamFree
idx 15 0x120f5058 Get3DPosition
```

### Outcome

**B — вызывается косвенно.** Путь: WndProc `0x120C99D8` (`msg == 0x8001`)
→ `call 0x120C13F4` → `jmp 0x120D250C` → `jmp [0x120F501C]` =
`DARE_MusicHandleEvents`.

Вывод «мёртвый импорт» (Outcome A из брифа) **не подтверждён**: бриф искал
только адреса thunk/IAT (`0x120D250E`/`0x120F501C`), а реальный вызов идёт
через обёртку `0x120C13F4`, на которую эти адреса не указывают. Прямого
`E8`-вызова на сам thunk действительно нет, но это не значит «не вызывается».

Замечания / остаток:

- Точный отправитель оконного сообщения `0x8001` (`PostMessage`/`SendMessage`)
  в `Client.dll` не локализован. В `dare.dll` рядом с `DARE_MusicHandleEvents`
  (`0x10009EC0`) есть `push 0x8001` в `DARE_MusicPrepare` (`0x10009E60`) —
  только корреляция, не доказанный источник сообщения.
- Нужно ли порту поведенческое соответствие — отдельная задача; в рамках B4
  код порта не меняется.
