# P8c-followup — ambient scheduling + `vol_b`: research

Дата: 2026-12-10. Задача: Task 1 плана P8c-followup.
Спека: `docs/specs/2026-12-10-p8c-followup-ambient-scheduling-design.md`.

## 0. Файлы / ревизия

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |

Инструмент: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`,
декомпилят `.local/decomp/client/decompiled.c`.

## 1. Громкость

- `FUN_120bd02c` play path: `0x120bd2bd fld dword ptr [rec+0x20]` — громкость
  берётся из `+0x20`.
- `cfg = [DAT_12106b08+0x8c]`; `0x120bd2b7 je 0x120bd642` — при `cfg==0`
  выход без запуска.
- `FUN_120bcd1c`: `0x120bcf08 fld [rec+0x20]`,
  `0x120bcfb0 fild [cfg+0x8c]; 0x120bcfb6 fmul [rec+0x20]`.
- `vol_a` (`+0x1c`) — не громкость: `0x120bd4a3 push [rec+0x1c];
  0x120bd4af call 0x120bf7c4` (`DARE_ChannelSetEAXMix`).
- Live mapping P8c: `+0x1c = vol_a (field4)`, `+0x20 = vol_b (field5)`.

## 2. Планировщик

- `0x120bd069 call 0x120bf800` (`DARE_ChannelIsActive` wrapper),
  `0x120bd06e cmp eax,1; 0x120bd071 je return` — активный канал не
  перезапускается.
- `0x120bd095 cmp [rec+4],[this+0x78]; 0x120bd09c jae 0x120bd262`:
  `rec[+4] < prevFrame` → перепланировать (`next = now + interval`),
  иначе (окно `prevFrame <= rec[+4] <= now`) — запуск.
- Интервалы (decompiled `FUN_120bd02c`, строки 123462–123475):
  `base = rec[+0x2c]`; флаг `0x8` и `base < rec[+0x30]` →
  `next = now + base*100 + ROUND((b-a)*100 * rand01)`, иначе
  `next = now + base*100`; `rand01 = _rand()/32768`.
- Флаги: `0x1` night-only, `0x2` day-only (сравнение с `1.0`/`0.0`),
  `0x8` random interval, `0x80` loop.
- Группы `+0x38` (один участник/проход, отсечка 60 s) — в `l1_1` `d=0`,
  не моделируются.

## 3. `l1_1` записи

| # | path | vol_b | field6 | field7 | a | b | c |
|---|---|---|---|---|---|---|---|
| 0 | mech.wav | 1.0 | 4.1 | 63.8 | 25 | 40 | 0x80 |
| 1 | bulk.wav | 0.70 | 3.9 | 60.5 | 14 | 43 | 0x8 |
| 2 | bulk.wav | 0.76 | 3.7 | 52.9 | 14 | 31 | 0x8 |
| 3 | bulk.wav | 0.70 | 3.4 | 50.4 | 12 | 31 | 0x8 |

`mech` — loop; `bulk` — one-shot, пауза `a*100 … b*100` мс после клипа.

## 4. Остаток (вне среза)

- Кривая затухания/пана DARE (`dare.dll`) — следующий подпроект;
  «mech громче» не лечится `vol_b` (у mech `vol_b=1.0`).
- Начальное значение `rec[+0x04]` live не снято; модель «просрочен →
  планировать» соответствует ветке кода.
- Группы `+0x38`, `0x4`, `0x40`, `0x100`, continuous day/night
  crossfade интервала — не моделируются.
- Pending-start guard (`seen_active` / `pending_deadline_ms`, grace
  `max(a*100, 250 ms)`) — порт-обработка (в оригинале аналога нет):
  поставленный, но не материализованный в аудио-callback старт ограничен
  дедлайном и перепланируется, чтобы потерянный/отброшенный голос не
  блокировал эмиттер (wedge).

## 5. Команды

```powershell
$od=".local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd02c --stop-address=0x120bd0a2 "I:\Games\Златогорье-2\Client.dll"
```
