# P8-B3 — day/night ambience policy design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Закрытие P2 P8-audit **P8-B3**. Research:
`docs/research/p8b3-daynight-policy.md`. Решение: **D-131**.

## 1. Цель

Подтвердить политику day/night **ambience** в оригинале: кто выбирает
`dayloop`/`nightloop` (host/Client), stream vs sample, порог переключения,
кроссфейд/громкости, и совпадает ли порт (`Soundscape`:
`day_night_factor>=0.5`, fade `gv_sound_fading`). Positional day/night flags
(`c&0x1/0x2`) уже покрыты P8-B9 и не входят.

## 2. Evidence (исходное)

- SENV: `music`, `day_ambient`, `night_ambient`; `l1_1` — music `GL06`,
  dayloop/nightloop (P8b).
- P8c research: Client покадрово обновляет streams
  `+0x1c/+0x20/+0x24/+0x28/+0x2c/+0x30`; daynight factor с
  `DAT_12110ef8` vtable `+0xc`; кроссфейд-множитель `(1−f)`/`f`.
- DARE: music/ambient — `StreamCreateFile`/`StreamPlay` (loop flag `0x4`),
  volume через `ChannelSetAttributes`/stream volume.
- P8b audit: порог `0.5` и fade `300` — provisional; stream-vs-sample и
  host policy не подтверждены → P8-B3.
- Порт: `Soundscape::apply` (music stream + day/night stream),
  `set_day_night(day_night_factor>=0.5)`, fade `gv_sound_fading` (300),
  `set_ambient_volume(gv_sound_effect_vol)`.

## 3. Scope

Входит:

- Static Client: точные поля/переменные day/night ambient streams
  (`FUN_120bc5a4`, `FUN_120bcd1c`), формула factor, порог, кроссфейд,
  когда стартует/меняется поток, DARE stream/sample.
- Host: где SENV names передаются в Client (GetClientAPI/vtable), кто
  решает день/ночь (factor source).
- Live attempt: сменить день/ночь в игре (сон/время) и снять
  factor/streams, если доступно; иначе `unverified`.
- Port comparison: threshold/fade/stream choice vs original.
- Update P8-7/B3, matrix, STATUS/PROJECT, D-131.

Не входит:

- Positional `c&0x1/0x2` (P8-B9), EAX, group `+0x38`, Android lifecycle.
- Изменение кода порта (при расхождении — отдельная задача).

## 4. Research gates

`docs/research/p8b3-daynight-policy.md`:

1. `FUN_120bcd1c`/`FUN_120bc5a4`: поля stream-хэндлов, factor source
   (`DAT_12110ef8` vtable `+0xc`), формула/порог переключения
   day↔night, кроссфейд (линейный `(1−f)`/`f`? непрерывный?),
   минимальные/максимальные громкости.
2. DARE: stream vs sample для music/ambient; loop flag; где volume
   (`ChannelSetAttributes`/stream play).
3. Host: как SENV names/музыка передаются в Client; есть ли отдельная
   логика day/night (или всё в Client по factor).
4. Live attempt (если возможно): сменить время/день-ночь (сон/консоль),
   снять factor и активные handles/volumes; записать provenance.
   Если недоступно/невоспроизводимо — `unverified`.
5. Port comparison: `Soundscape` threshold 0.5/fade 300/streams vs
   evidence; при расхождении — задача.

## 5. Outcomes

- **A. Port matches:** threshold/fade/stream policy соответствуют
  оригиналу → B3 закрыт, P8-7 поднят (или покрыт) с evidence; код не
  меняется.
- **B. Port deviates:** зафиксировать (например, непрерывный crossfade vs
  snap 0.5), завести отдельную задачу; код не менять в этом срезе.
- **C. Unverified:** live недоступен и static неоднозначен; оставить
  partial, записать что нужно.

## 6. Deliverables

- `docs/research/p8b3-daynight-policy.md`.
- Правки audit P8-7/B3, matrix, STATUS/PROJECT.
- `docs/DECISIONS.md` **D-131**.
- План/checkboxes.

## 7. Критерии приёмки

- Factor/порог/кроссфейд/stream-vs-sample evidence с RVA/live или
  задокументированной недоступностью.
- Port comparison; outcome A/B/C; при B — отдельная задача.
- Audit/matrix/STATUS/PROJECT/D-131; production-код не изменён; docs UTF-8.

## 8. Риски

- Смена дня/ночи требует игрового времени/сна; live может быть
  недоступен — тогда static + C.
- Порог может быть не 0.5, а точное 0/1 с отдельным кроссфейдом.
- Host может владеть names/переключением; static host может быть
  неразрешим.
