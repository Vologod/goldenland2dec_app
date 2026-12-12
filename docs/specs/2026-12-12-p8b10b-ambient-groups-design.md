# P8-B10b — ambient groups `+0x38` design

Дата: 2026-12-12. Статус: proposed (ожидает review пользователя).

Закрытие follow-up **P8-B10b** из P8 P3 residual package (D-136).
Исходный sweep: `docs/research/p8-p3-residuals.md` §B10; группы используются
на `l12_1.lvl` (4× `sounds\locations\water.wav`, group=1) и `l1_2.lvl`
(2× `sounds\locations\L1_2\sverch.wav`, group=1), все групповые записи —
loop (`c=0x80`). Порт `Ambience` группы не моделирует.

## 1. Цель

Повторить оригинальный group-планировщик SENV-записей (`manager+4 + i*0x3c`,
поле `+0x38`) так, чтобы на кампанийных уровнях играл один участник группы,
а не все сразу; non-group эмиттеры (`d==0`) и текущий scheduler не меняются.

## 2. Scope

Входит:

- Research-гейт: точная модель group-цикла `FUN_120bc5a4`
  (`Client.dll` RVA `0xBC5A4`) и group-ветки `FUN_120bd02c` (RVA `0xBD02C`):
  уникальные id, ветка «активный/будущий участник» vs «idle → random pick»,
  окно `prev < next <= now`, формула выбора, отсечка `60000 ms`.
- `audio::Ambience`: поле `Emitter::group`; group-проход по уникальным id;
  вынесенный `advance`/start с общим lifecycle/pending-grace.
- Тесты: unit (`test_ambience`) + real-data (`gl_audio_real_tests`) на
  `l12_1`/`l1_2`.
- Docs: research, D-137, STATUS/PROJECT/matrix/audit.

Не входит:

- Группы вне SENV ambient; изменение non-group scheduling.
- Додумывание неподтверждённых ветвей (60 s/one-shot), если дизасм не
  пиннит их; тогда — явный residual.
- EAX/reverb, occlusion, ручные audible-гейты (пользователь).

## 3. Evidence (исходное, до research-гейта)

- `docs/research/p8c-positional-audio.md` §7: `FUN_120bc5a4` собирает
  уникальные group id `+0x38`, для каждой группы планирует участников;
  `FUN_120bd02c` при `+0x38!=0`, day-night `0/1` и минимальном зазоре
  `now − other[+0x04] > 60000 ms` переносит `next` на
  `now + ROUND((adj+magic)*100*rand01)`; иначе — обычный интервал.
- `decompiled.c`: group-цикл `123096–123205`, group-ветка
  `123427–123460`, random pick `123176–123198`, окно matured
  `123157–123161`.
- `docs/research/p8-p3-residuals.md` §B10: `2/175` уровней с группами;
  записи `l12_1` #4–#7 и `l1_2` #1–#2 (`c=0x80`, `group=1`).

Декомпилятор ненадёжен для регистровых аргументов/циклов — модель
подтверждается `llvm-objdump`, а не только `decompiled.c`.

## 4. Research gates

`docs/research/p8b10b-ambient-groups.md`:

1. **Group-цикл** (`0x120BC5A4`): дизасм области после обработки
   не-групповых записей; подтвердить:
   - сбор уникальных (в т.ч. `0`) `+0x38`;
   - условие «активный (`ChannelIsActive==1`) ИЛИ `prev < next`»;
   - старт всех участников окна `prev < next <= now` при этом условии;
   - idle-ветку: random pick участника группы (формула индекса), day/night
     гейт выбранного.
2. **Group-ветка** `FUN_120BD02C` (`0x120BD02C`): подтвердить `60000 ms`
   cutoff (условие, инициализация минимума зазора, формула `next`),
   когда он применяется, и что происходит при `next < prev` без cutoff.
3. **Инициализация `+0x04`** (next) для group-записей: host/SENV и
   Client load-time, чтобы корректно сопоставить с `Emitter::next_ms`.
4. Записать всё с RVA/инструментом/наблюдением; неподтверждённое —
   `unverified` (не додумывать).

**Outcome A:** модель пиннится достаточно для loop-group parity (единый
активный участник, random первый выбор). **Outcome B:** часть логики
(60 s/one-shot) не пиннится — реализуем только подтверждённое, фиксируем
residual в STATUS, B10b закрывается scoped. **Outcome C:** не пиннится
ничего сверх известного — B10b остаётся partial, план по коду не
исполняется, docs фиксируют, что проверено.

## 5. Модель порта (Outcome A/B)

- `Emitter` получает `std::uint32_t group = 0`; `apply` копирует `sound.d`.
- `update`:
  - lifecycle (`handle`/`seen_active`/pending grace) — как сейчас, для всех.
  - `group == 0` — текущая логика без изменений.
  - `group != 0` — по уникальным ненулевым id:
    - `busy = ∃ member: (handle!=0 && is_active) || next_ms > prev_ms_`;
    - если `busy` — для каждого участника с `prev_ms_ < next_ms <= now_ms`
      выполнить start/advance;
    - иначе (idle, все `next_ms <= prev_ms_`) — выбрать одного участника
      формулой оригинала (с `random_`), применить day/night гейт и
      start/advance.
- `advance` (общий с текущим путём): если `next_ms < prev_ms_` — для
  group-записи применить подтверждённую 60 s-ветку (если Outcome A) или
  обычный `schedule` (если Outcome B); если `next_ms` в окне — start
  (factory/play/grace); гейт/volume — как сейчас.
- Start-код выносится в приватный метод, чтобы non-group и group пути не
  дублировались.

Кэмпейн: все group-записи — loop, поэтому ожидаемо один случайный loop на
группу; при остановке активного — группа снова может выбрать участника.

## 6. Тесты

- `tests/audio/test_ambience.cpp`:
  - две loop-записи одной группы → после первого `update` (schedule) и
    второго — открыт ровно один stream; выбранный детерминирован
    инъецированным RNG;
  - `group=0` эмиттеры открываются независимо (регрессия);
  - day/night гейт блокирует group-выбор (night-only в день);
  - после остановки активного участника группа выбирает следующего;
  - если Outcome A: `60000 ms` cutoff переносит `next` и не стартует.
- `tests/audio/test_ambience_real.cpp` (новый, в `gl_audio_real_tests`,
  гейт `GL_GAME_DIR`, `gl_audio`+`gl_assets`):
  - `l12_1`/`l1_2` через `GameVfs`+`parse_lvl` → `Ambience::apply`;
    counting fake factory/loader; после двух `update` — ровно один stream на
    группу (assert по путям), non-group due-эмиттеры не подавлены.
- Focused: `gl_audio_tests`, `gl_audio_real_tests`; closure — полный
  `ctest` с `GL_GAME_DIR`.

## 7. Deliverables

- `src/audio/include/gl/audio/ambience.hpp`, `src/audio/src/ambience.cpp`.
- `tests/audio/test_ambience.cpp`, `tests/audio/test_ambience_real.cpp`,
  `tests/audio/CMakeLists.txt` (регистрация real-test).
- `docs/research/p8b10b-ambient-groups.md`.
- `docs/DECISIONS.md` **D-137**.
- `docs/STATUS.md`, `docs/PROJECT.md`, `docs/research/parity-matrix.md`
  (P8-8), audit backlog (B10b).

## 8. Критерии приёмки

- Research: group-цикл/выбор/cutoff подтверждены (или явно unverified),
  с RVA/инструментом.
- `Ambience` моделирует group для loop-записей: `l12_1`/`l1_2` дают
  ровно одного группового участника; `group=0` без регрессий.
- Unit + real тесты зелёные; полный `ctest` с `GL_GAME_DIR` зелёный.
- Docs UTF-8 `nul=0`/`bom=False`; D-137; STATUS/PROJECT/matrix/audit.
- Manual audible gate — пользователь (агент pass не подтверждает).

## 9. Риски

- Декомпилятор группового цикла ненадёжен (регистры/счётчики) → дизасм
  обязателен; при неподтверждении — Outcome B/C, не угадывать.
- Group-ветка `60000 ms` зависит от источника `+0x04`; mapping на
  `next_ms` может остаться unverified — тогда реализуем loop-gate без
  cutoff и документируем.
- Pending-grace (порт-механика) не должен блокировать выбор в группе;
  покрыть тестом «активный не перезапускается, idle группа выбирает».
- Real-test с counting factory не должен зависеть от реального аудио;
  использовать stub-stream.
