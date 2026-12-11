# P8-B9 — Scheduler flag semantics resolution design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Закрытие P2 P8-audit **P8-B9**. Research: `docs/research/p8b9-scheduler-flags.md`.
Решение: **D-127**.

## 1. Цель

Снять противоречие в трактовке битов `+0x34` записи эмбиента:
P8-8 detail называет `0x8` loop и `0x80` 3D-attenuation, а p8c-followup и
live данные — `0x8` random interval, `0x80` loop. Нужно развести флаги
SENV-записи (`+0x34`) и DARE sample flags, зафиксировать каждую бит-семантику
с адресами инструкций и live-значениями, и либо закрыть B9, либо завести
отдельную задачу, если порт окажется неверным. Production-код не меняется.

## 2. Evidence (исходное)

- p8c research §2/§7: `+0x34` биты `0x1` night-only, `0x2` day-only,
  `0x4` random position offset, `0x8` random interval, `0x40` 2D,
  `0x80` loop, `0x100` mono/3D-VAM.
- P8-аудит §2.8: `0x8` loop (`0x120BD19A–0x120BD226`), `0x80` 3D-attenuation
  (`0x120BCEC6`, `0x120BD33C`); там же отмечено расхождение с p8c/live.
- Live `l1_1`: mech `c=0x80` (слышен как loop), bulk `c=0x08`
  (one-shot, случайный интервал) — согласуется с p8c.
- Порт: `Ambience` использует `0x80`=loop, `0x8`=random/`a<b`; real-тест
  `l1_1` проверяет mech `0x80`, bulk `0x08`.

## 3. Scope

Входит:

- Static Client: для каждого бита `+0x34` (`0x1/0x2/0x4/0x8/0x40/0x80/0x100`)
  найти проверки/ветки и записать адреса; отдельно найти DARE sample flags
  (`FUN_120bf928`/`FUN_120bf27c`/sample set), чтобы объяснить возможную
  путаницу audit `0x8`/`0x80`.
- Live: подтвердить значения `c` на `l1_1` (уже есть capture) и, если
  возможно, поведение (loop vs one-shot) без изменения кода.
- Сравнить с портом (`Ambience` flags) и real-тестами.
- Обновить audit P8-8/B9, matrix, STATUS/PROJECT, D-127.

Не входит:

- Изменение кода порта (при реальной ошибке — отдельная задача).
- P8-B14 (`+0x2C` runtime mutation).
- Новые live-интервенции в игру сверх read-only `--audio-scan`.

## 4. Research gates

`docs/research/p8b9-scheduler-flags.md`:

1. `FUN_120bc5a4`/`FUN_120bd02c`/`FUN_120bcd1c`: каждая проверка бита
   `+0x34` с VA и наблюдаемым поведением (loop, interval, day/night,
   random position, 2D, VAM).
2. DARE sample flags: где `0x8`/`0x80` относятся к sample/stream API
   (`FUN_120bf928` loop arg, `FUN_120bf27c` VAM), а не к SENV record.
3. Live: capture `l1_1` c values; при возможности сопоставить
   `mech`/`bulk` поведение (loop/one-shot/random interval).
4. Вывод: таблица «бит → смысл → evidence (VA/live)»; порт comparison.
5. Если semantics не удаётся снять — `unverified`/partial, без догадок.

## 5. Outcome

- **A. P8-8 detail ошибочен, p8c/port верны:** исправить audit P8-8/B9,
  перевести P8-8 в `verified`, закрыть B9 (D-127). Код не меняется.
- **B. Порт ошибается:** зафиксировать расхождение и завести P1/P2 задачу
  (в этом срезе код не менять).
- **C. Неоднозначно:** оставить partial, записать, что нужно (live
  поведение/driver), без изменения кода.

## 6. Deliverables

- `docs/research/p8b9-scheduler-flags.md`.
- Правки `docs/research/parity-audit-p8-2026-12-10.md` (P8-8/B9),
  `docs/research/parity-matrix.md`, `docs/STATUS.md`, `docs/PROJECT.md`.
- `docs/DECISIONS.md` **D-127**.
- План и checkboxes.

## 7. Критерии приёмки

- Каждый бит `+0x34` имеет evidence (VA/live) и не смешан с DARE sample flags.
- Порт comparison: совпадает/не совпадает; при несовпадении — задача.
- P8-8/B9/matrix/STATUS/PROJECT обновлены; D-127.
- Production-код не изменён; docs UTF-8; manual gates не подтверждаются агентом.

## 8. Риски

- Audit `0x8`/`0x80` могли относиться к разным структурам; нужно явно
  показать базовый указатель/offset каждой проверки.
- Live capture может быть от другой позиции/сессии; фиксировать provenance.
- Если порт верен, это только docs closure; P8-8 статус можно поднять в
  verified, но не менять реализацию.
