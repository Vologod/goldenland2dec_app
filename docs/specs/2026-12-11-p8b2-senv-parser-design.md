# P8-B2 — SENV parser body research design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Закрытие P2 P8-audit **P8-B2**. Research:
`docs/research/p8b2-senv-parser.md`. Решение: **D-133**.

## 1. Цель

Найти тело парсера `BLK_SENV` (`48 B → in-memory 0x3C`), который host
`GoldenLand.exe` вызывает через runtime-vtable `[0x46D864]`, и подтвердить
маппинг/семантику. Закрыть последний P2 P8 (B2) или зафиксировать
расхождение. Production-код не меняется.

## 2. Evidence (исходное)

- Host `GoldenLand.exe` парсит `BLK_SENV` (`0x4272AA` push `0x484CA8`),
  затем `0x4272CD` — virtual call `[0x46D864]` (BSS). Объект/vtable
  создаётся в runtime, тело статически не найдено (P8-аудит).
- Live `l1_1`: 48B-записи → `0x3C` поля (P8c/P8-B1), включая `a=25` в
  SENV; Client reader `0x120BDBC0` пишет `a`, нулит при `c&0x80`.
- Неизвестно: vtable/функция — host-класс, Client API или иная; как
  host передаёт записи (структура/вызов).

## 3. Scope

Входит:

- Static: xrefs/writes к `0x46D864`, поиск vtable/объекта; Ghidra/objdump
  GoldenLand.exe; если vtable статически не разрешается — live.
- Live read-only: добавить в `tools/live/gl_live_capture` generic
  `--peek-module <dll> --peek-rva <hex> [--peek-count <n>]` (read-only
  `OpenProcess`+`ReadProcessMemory`), снять `[0x46D864]` и vtable-слоты;
  определить модуль/адрес функции; disasm/decompile.
- Подтвердить `48 B → 0x3C` mapping/поля; сравнить с портом/P8c.
- Update B2, matrix, STATUS/PROJECT, D-133.

Не входит:

- Изменение production-кода.
- Повторный полный аудит всех SENV-полей (уже live P8-B1); только
  parser body/семантика.
- Новые live-инъекции/запись в процесс.

## 4. Research gates

`docs/research/p8b2-senv-parser.md`:

1. Static host: xrefs к `0x46D864` (push/mov), поиск записи vtable/объекта;
   если BSS-only — зафиксировать.
2. Live: `--peek-module GoldenLand.exe --peek-rva 0x46D864` (в игре) →
   pointer; peek vtable slots; определить модуль/базу (ASLR-safe), адрес
   функции.
3. Disasm/decompile найденной функции: сигнатура/аргументы, чтение 48 B,
   запись 0x3C, вызовы Client (`0x120BDBC0`?) или host-код, обработка
   path/x,y,z/vol_a/vol_b/field6/7/a,b,c,d.
4. Сравнить маппинг с P8-B1/live и портом (parser в `assets/lvl.cpp`).
5. Outcome A (найдено/совпадает), B (расхождение → backlog), C
   (unverified).
6. Если vtable указывает на уже известный Client reader — записать это
   как результат (B2 закрывается без нового кода).

## 5. Peek tool (если нужен)

- Добавить в `gl_live_capture` read-only режим:
  - `--peek-module <module>` (GoldenLand.exe/Client.dll), `--peek-rva <hex>`,
    `--peek-count <n>` (default 64);
  - OpenProcess VM_READ|QUERY, find_module (ASLR), read bytes, print
    hex+ASCII; no writes/injection.
- 32-bit, exe ignored; README.

## 6. Deliverables

- `docs/research/p8b2-senv-parser.md`.
- `tools/live/gl_live_capture.cpp`/README (peek mode, если использован).
- `docs/DECISIONS.md` **D-133**.
- Audit/matrix/STATUS/PROJECT; план.

## 7. Критерии приёмки

- Vtable/parser function адрес и модуль, с evidence (static/live).
- `48B→0x3C` body/семантика подтверждена или расхождение зафиксировано.
- B2 closed (A) или open с задачей (B/C); docs UTF-8; production-код не
  изменён.

## 8. Риски

- Vtable инициализируется поздно/меняется; live peek может дать NULL до
  загрузки уровня — снимать после l1_1.
- Host-функция может быть недоступна декомпилятору; дизассемблер
  обязателен для регистровых аргументов.
- ASLR: VA/RVA считать от фактической базы.
