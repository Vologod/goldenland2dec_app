# P8 P3 residual package — design

Дата: 2026-12-12. Статус: proposed (ожидает review пользователя).

Закрытие остатка P8 (P3-пункты): **P8-B4** (`MusicHandleEvents`), **P8-B6**
(DARE extra args), **P8-B8** (general rolloff), **P8-B10** (group `+0x38`),
**P8-B11** (`speak_vol`), **P8-B15** (tool naming). Один spec = один plan =
шесть задач. Research-факты — в `docs/research/p8-p3-residuals.md`.

Опирается на P8 parity audit (`docs/research/parity-audit-p8-2026-12-10.md`),
research `p8c-positional-audio.md`, `p8c-followup-ambient-scheduling.md`,
`p8d-ds3d-distance-pan.md`, `p8b7-eax.md`.

## 1. Цель

Снять последние открытые P3-пункты P8-аудита: доказать/задокументировать
поведение оригинала, закрыть расхождения порта, где evidence это требует, и
обновить паритет-матрицу/STATUS/DECISIONS. Production-код меняется только в
B8 и (при подтверждении) B11; B4/B6/B10/B15 — research/доки (B10 может дать
follow-up).

## 2. Scope

Входит:

- B4: статически определить, вызывается ли `DARE_MusicHandleEvents` в
  оригинале, или это мёртвый импорт.
- B6: доименовать дополнительные аргументы `DARE_SamplePlay3DEx@32` и
  `DARE_StreamPlay@16` и описать их использование.
- B8: общая rolloff-формула `min/(min+rolloff·(d−min))` в позиционном
  аудио, rolloff — свойство listener (дефолт `1.0f`).
- B10: data sweep всех `.lvl` на group `+0x38` (`d`); закрыть как inert или
  завести отдельную задачу на моделирование.
- B11: подтвердить и применить `gv_sound_speak_vol` к диалоговой озвучке.
- B15: переименовать tool-поле `timer_other` → `path_ptr` и обновить доки.

Не входит:

- Моделирование group-планировщика (`+0x38`), если sweep найдёт группы —
  отдельная задача (см. B10 Outcome B).
- EAX/reverb, occlusion, Android lifecycle, surround speaker configs.
- Изменение day/night, loop/one-shot, SENV-парсера, camera mode.

## 3. B4 — `MusicHandleEvents` callcheck

Evidence: audit §2.7 — `_DARE_MusicHandleEvents@0` IAT `0x120F501C`, thunk
`0x120D250E jmp [0x120F501C]`, прямой `E8`-вызов не найден.

Задача:

- Скан Client.dll на ссылки на thunk `0x120D250E` и IAT-слот `0x120F501C`
  сверх самого thunk (не-`E8` вызовы, таблицы указателей, vtable, `.data`
  dword). Сравнить с другими DARE-импортами (известные call-site'ы).
- Проверить host `GoldenLand.exe`/`Server.dll` на импорт/косвенный вызов.
- Зафиксировать в research: адреса ссылок или доказанное отсутствие.

Outcomes:

- **A. Мёртвый импорт** (только self-thunk): B4 закрыт, порт не вызывает
  `MusicHandleEvents` — корректно; код не меняется.
- **B. Вызывается косвенно:** записать путь; если порту это нужно
  поведенчески — отдельная задача; здесь код не меняется.
- **C. Не доказано:** оставить partial, записать, что проверено.

## 4. B6 — DARE extra arguments naming

Evidence: audit §2.10 — `SamplePlay3DEx@32` `0x10005570`, `StreamPlay@16`
`0x10007340`; Client call-sites `0x120BF9BF/A42`, `0x120BFAC2..D0`,
`0x120BD4D7..EE`.

Задача:

- Дизасм `dare.dll` обеих функций (формат-строки `0x10026758`
  `DARE_SamplePlay3DEx(handle, volume, loop)`, `0x10026A1C`
  `DARE_StreamPlay(handle, flush, flags)`), определение соглашения
  (`@32`/`@16`) и ролей всех аргументов: loop/flags/volume/reserved.
- Сверить с тем, что реально кладёт Client (`push` порядок и значения).
- Назвать extras в research (для `SamplePlay3DEx`: аргументы 4..8; для
  `StreamPlay`: аргумент 4) и указать, используются ли они.

Outcome: research-доки + обновление matrix P8-10 caveat. Если найден
семантический пробел в порте — отдельная задача; здесь код не меняется.

## 5. B8 — general rolloff formula

Evidence: `dsound.dll` `FUN_510a5ec0` — `gain = min/(min +
rolloff·(d−min))`, `d≤min → 1`, `rolloff≤0 → 1`, `d>max → mute/clamp`;
rolloff — listener `+0x5c`; оригинал шлёт `DARE_Set3DFactors(-1,1,1)`
(rolloff=1). Порт сейчас `min/d`.

Модель:

- `Mixer::Listener` получает `float rolloff = 1.0f`; `set_listener(const
  Listener&)` сохраняет его в `listener_rolloff_`; 3-арг overloads ставят
  `1.0f`.
- В `mixer.cpp` для positional voice при `distance > min_distance`:
  `att = min_distance / (min_distance + rolloff·(distance − min_distance))`
  при `rolloff > 0`, иначе `att = 1.0f`; гейт `distance <= outer_radius` без
  изменений.
- При `rolloff == 1.0f` формула тождественна прежней `min/d`.

Тесты:

- `test_mixer`: rolloff=2 — затухание сильнее inverse-distance в
  контрольной точке; rolloff=0/отрицательный → `att=1`; существующие
  rolloff=1 кейсы без изменений (эквивалентность `min/d`).

## 6. B10 — group `+0x38` data sweep

Evidence: group `+0x38` (SENV `d`) — original: уникальные группы, не более
одного «созревшего» участника/проход + отсечка 60000 ms; live `l1_1` `d=0`
(p8c-followup §2). Порт группы не моделирует.

Задача:

- Новый real-тест (гейт `GL_GAME_DIR`, пропуск 77 без него): mount VFS,
  перечислить `levels/lvl/*.lvl` (ожидается 175), `parse_lvl`, проверить
  `environment.sounds[].d`; при ненулевых — вывести level/group counts.
- Запустить, записать `0/N` уровней с группами в research.

Outcomes:

- **A. Все `d == 0`:** B10 закрыт как inert (группы не влияют на кампанию);
  код `Ambience` не меняется; тест остаётся регрессией.
- **B. Есть `d != 0`:** зафиксировать уровни/группы; завести отдельную
  задачу на group-семантику (один участник/проход + 60 s). В этом срезе
  код не меняется, B10 остаётся partial с evidence.
- **C. Данные недоступны:** оставить partial, записать причину.

## 7. B11 — `gv_sound_speak_vol`

Evidence: регистратор `0x120029A7–0x12002A0E` — `gv_sound_speak_vol`
`0x12122AC0`, default `100` (`0x64`), глобал `0x12106B04`; Client dialog
path `0x120A12B5..0x120A1353` (load `0x120BFBA4`, play `0x120BF928`,
attributes `0x120BF730`). Порт читает `gv_sound_music_vol` и
`gv_sound_effect_vol`, но не `speak_vol`; `play_sound_effect` играет gain=1.

Research gate:

- Дизасм `0x120A12B5..0x120A1360`: найти чтение `0x12106B04`/конфиг-слота и
  как процент превращается в громкость пуска/атрибутов (0..1, округление,
  комбинация с effect volume), сверить с `0x120BF928`/`0x120BF730`.
- Live не требуется; если статически не изолируется — outcome C.

Модель (при Outcome A):

- `init_audio`: `speak_vol = config_.get_int("gv_sound_speak_vol")
  .value_or(100)`, `std::clamp(0..100)/100.0f` → `speak_volume_`.
- `play_sound_effect`: `mixer_->play(clip, speak_volume_)`; глобальный
  `--master-volume` остаётся в `Mixer` (не дублируется).
- Единицы/округление — как подтвердит research; при неоднозначности
  использовать простой процент (`/100`), зафиксировать как port choice.

Outcomes:

- **A. `speak_vol` применяется к диалоговой озвучке:** реализовать по модели,
  тесты ниже.
- **B. Не применяется к `D_PlaySound`:** задокументировать; код не меняется.
- **C. Не выяснено:** оставить partial, записать проверенное.

Тесты: `test_native_registry`/`test_dialogs` остаются зелёными (dispatch).
Гейн применяется в `glgame::play_sound_effect` (нет unit-seam у `App`);
отдельный helper ради теста не вводится — wiring проверяется ревью и
регрессией `gl_audio_tests`/`test_native_registry`/`test_dialogs`, плюс
full `ctest` с `GL_GAME_DIR`. Если research покажет, что гейн относится к
audio-слою (например, новый параметр `Mixer::play`), добавить focused
`test_mixer`.

## 8. B15 — tool naming

Evidence: `AudioRecord::timer_other` (`tools/live/gl_live_capture.cpp`) —
heap-указатель пути (`+0x08`), не таймер; README и `p8c` live-oracle
называют его `timer_other`/«timer/other».

Задача:

- Переименовать `AudioRecord::timer_other` → `path_ptr`; выходной токен
  `sound=id|path_ptr|...` (README формат-строку обновить).
- Обновить формулировки в `docs/research/p8c-positional-audio.md` и
  `tools/live/README.md`; поведение/формат значений не меняются.
- Пересобрать i686 `gl_live_capture.exe` (exe gitignored).

## 9. Проверка

- Focused: `gl_audio_tests` (`test_mixer` rolloff), новый group-sweep
  real-тест, `gl_audio_real_tests`, `test_native_registry`/`test_dialogs`.
- Полный `ctest` с `GL_GAME_DIR` (ожидается 23/23 + новый тест; число
  тестов может стать 24). Записать реальный вывод/время.
- Docs encoding: `nul=0`, `bom=False`.

## 10. Deliverables

- `src/audio/include/gl/audio/mixer.hpp`, `src/audio/src/mixer.cpp` (B8).
- `tests/audio/test_mixer.cpp` (B8); новый real group-sweep тест (B10).
- `tools/live/gl_live_capture.cpp`, `tools/live/README.md` (B15).
- `tools/glgame/main.cpp` (B11, только при Outcome A).
- `docs/research/p8-p3-residuals.md` (B4/B6/B8/B10/B11/B15 evidence).
- `docs/research/p8c-positional-audio.md` (B15 wording).
- `docs/DECISIONS.md` — записи по B8, B11, package closure.
- `docs/STATUS.md`, `docs/PROJECT.md`, `docs/research/parity-matrix.md`
  (P8-2/4/7/8/10/13), audit backlog.

## 11. Критерии приёмки

- B4/B6: статический evidence (ссылки/их отсутствие) и явный outcome.
- B8: формула + тест rolloff≠1; rolloff=1 без регрессий.
- B10: data sweep `0/N` (или список уровней с группами); outcome зафиксирован.
- B11: research-подтверждение + применение (Outcome A) или явный Outcome B/C.
- B15: поле/токен/доки переименованы, tool собирается.
- Full `ctest` с `GL_GAME_DIR` зелёный; docs UTF-8; manual audible gates
  B8/B11 — пользователь (агент pass не подтверждает).

## 12. Риски

- B4 может быть статически недоказуемым (косвенный vtable) → Outcome C с
  записью проверенного.
- B6 extras могут оказаться no-op/reserved — это валидный результат.
- B10 может найти группы → моделирование выносится отдельной задачей, чтобы
  не смешивать scheduler-поведение с этим пакетом.
- B11 семантика может отличаться (не percent, другой слот) → Outcome B/C;
  не подгонять.
- Новый real group-sweep тест читает все `.lvl`; следить за временем и
  пропуском без `GL_GAME_DIR` (exit 77), не ослаблять гейт.
