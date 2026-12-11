# P8-B16 — zero interval for loop records design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Исправление порта по **P8-B14 Outcome B**. Research:
`docs/research/p8b14-mech-interval.md`. Решение: **D-129**.

## 1. Цель

Повторить оригинальную запись для loop-эмбиента: Client SENV-ридер
`0x120BDBC0` обнуляет `a` при `c&0x80` (`0x120BE05D`), поэтому loop
стартует без `a*100` задержки и без 2500 ms pending-grace. Порт сейчас
использует raw `a` для всех записей и задерживает mech loop.

## 2. Scope

Входит:

- `audio::Ambience::apply`: для loop (`c&0x80`) `interval_min_ms=0` и
  `interval_span_ms=0`; one-shot bulk (`c&0x8`) без изменений.
- Тесты: loop с `a=25` открывается на втором `update` (без ~2.5 s
  задержки); существующие scheduler/volume/gate тесты скорректировать,
  если тайминги loop меняются; real `mech.a==25` в парсере остаётся
  (проверка raw формата).
- Docs: D-129, STATUS/PROJECT/backlog, matrix; закрыть P8-B16 и P8-B14.

Не входит:

- Zeroing в парсере/`LevelLoader` (raw `a` сохраняется для аудита).
- P8-B10 group, P8-B2 SENV parser, EAX.
- Изменение one-shot/random semantics (`c&0x8`, `a<b`).

## 3. Модель

В `Ambience::apply` после вычисления flags/loop:

```cpp
emitter.loop = (sound.c & 0x80u) != 0;
if (emitter.loop) {
    emitter.interval_min_ms = 0;
    emitter.interval_span_ms = 0;
} else {
    emitter.interval_min_ms = deciseconds_to_ms(sound.a);
    if ((sound.c & 0x8u) != 0 && sound.a < sound.b)
        emitter.interval_span_ms = deciseconds_to_ms(sound.b - sound.a);
}
```

Следствия:
- первый `update` schedule → `next_ms = now`; второй `update` играет loop
  (нет `a*100` задержки);
- pending grace = `max(interval_min, 250) = 250 ms` (пол, а не 2500);
- bulk/one-shot без изменений (`a=14/12`, `b`).

## 4. Тесты

- Unit: loop `a=25` — `apply`, `update(1000)` (schedule), `update(1001)` →
  stream открыт (в отличие от старого поведения, где открывался ~3500).
- Unit: loop `a=25` pending grace использует 250 ms (при необходимости
  адаптировать существующий `zero-interval` тест/наблюдение).
- Bulk one-shot/random: существующие тесты без изменений.
- Real `l1_1`: парсер всё ещё отдаёт `mech.a=25`; Ambience применяет
  zero-loop (это проверяется unit-таймингом/логами, не raw полем).
- Full `ctest` с `GL_GAME_DIR`; `glgame --help` без изменений; manual
  audible gate — пользователь (mech loop без задержки).

## 5. Deliverables

- `src/audio/src/ambience.cpp` + `tests/audio/test_ambience.cpp`.
- `docs/DECISIONS.md` **D-129** (P8-B16 closed; P8-B14 closed).
- `docs/STATUS.md` (completed, backlog B16/B14 done), `docs/PROJECT.md`,
  `docs/research/parity-matrix.md` (B14/B16).
- Spec/plan updates.

## 6. Критерии приёмки

- Loop `a>0` не задерживает старт (`a` не используется для loop) и grace
  250 ms; bulk/one-shot без регрессий.
- Real `mech.a=25` parse preserved.
- Full `ctest` 23/23 (0 failed); `gl_audio_tests` green.
- D-129; STATUS/PROJECT/matrix; manual gate open.

## 7. Риски

- Некоторые существующие тесты могли неявно ожидать старую loop-задержку;
  обновить ожидания по новому поведению, не ослабляя проверки.
- Grace-floor 250 ms — уже введён в P8c-followup; не менять без причины.
- Original `a=0` state также означает, что loop не перепланируется после
  окончания (loop непрерывен); это уже поведение порта.
