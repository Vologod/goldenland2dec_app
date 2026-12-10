# P8d — DARE/DS3D distance attenuation + stereo pan design

Дата: 2026-12-10. Статус: approved (пользователь, 2026-12-10).

Продолжение P8c/P8c-followup. Research: `docs/research/p8d-ds3d-distance-pan.md`
(создаётся Task 1 плана). Решение: **D-123**.

## 1. Цель

Заменить provisional-модель позиционного эмбиента (`att = 1 − (d−inner)/
(outer−inner)`, `pan = dx/outer`) на модель DirectSound3D, которую реально
использует оригинал через `dare.dll`: inverse-distance затухание от
`minDist` (`field6`) и stereo-панорама по ориентации слушателя. Это
устраняет user-oracle расхождение «mech громче оригинала» и неверную
панораму (сейчас `dx/outer` почти центрирует источники вдали).

## 2. Scope

Входит:

- `audio::Mixer`: listener 3D (x,y,z) + фиксированная изо-ориентация
  оригинала; positional voice — DS3D-эквивалентные distance gain и
  stereo pan; гейт по 3D-расстоянию.
- `audio::Ambience`/`glgame`: передача `z` слушателя (camera cells,
  `z=1.5` для режимов 0/1).
- Research Task 1: статическое извлечение формул из `dsound.dll`
  (Ghidra, RTTI/vtable) + сверка с Wine `sound3d.c`, числовая таблица.
- Тесты: Mixer gain/pan reference-table; Ambience регрессия; full ctest;
  manual audible gate.

Не входит:

- EAX/reverb (`DARE_SetEAXParameters`, `ChannelSetEAXMix`), occlusion/
  obstruction, cone (в оригинале 360°/360°), doppler (velocity = 0).
- Multi-speaker/surround конфигурации: порт моделирует stereo
  (Wine `DSSPEAKER_STEREO`/headphone: speaker angles `−90°/+90°`).
- Другие режимы камеры (2, `z=30`, orientation `(0,0,−1)/(0,−1,0)`);
  режим 0/1 остаётся как в P8c.
- Global-map `.dsc`, UI/weather, Android lifecycle.

## 3. Evidence (до дизайна)

- `dare.dll` SHA-256
  `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31`,
  ImageBase `0x10000000`.
  - `DARE_ChannelSet3DAttributes` (RVA `0x8d70`) вызывает методы
    `IDirectSound3DBuffer` (`+0x48` min distance, `+0x44` max distance,
    `+0x40` cone angles, `+0x34` cone out volume, `+0x3c` out volume).
  - `DARE_Apply3D` (RVA `0x5c20`) вызывает listener vtable `+0x44`
    (`CommitDeferredSettings`); `DARE_Set3DFactors` (RVA `0x5d70`)
    пропускает аргумент `< 0` и ставит rolloff/doppler.
  - ⇒ затухание/панорама считаются **в DirectSound3D**, не в DARE.
- `dsound.dll` (SysWOW64) SHA-256
  `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5`,
  version `10.0.22000.2176`, ImageBase `0x51080000`; строки классов
  `C3dObject`, `CSw3dObject`, `CMultiPan3dObject`, `C3dListener`.
- Wine reference `dlls/dsound/sound3d.c` (`DSOUND_Calc3DBuffer`):
  `d=clamp(|source−listener|, min, max)`; `d = min + (d−min)*rolloff`;
  `gain = min/d` (inverse, −6 dB на удвоение); pan — equal-power между
  двумя соседними speaker angles (stereo `−90°/+90°`).
- Client (`Client.dll` `FUN_120bcd1c`): listener pos = camera cells,
  `z=1.5` (режимы 0/1), front `(0,−1,0)`, top `(0,0,1)`;
  `Set3DFactors(-1,1,1)`; источники `z=0`, `minDist=field6`,
  `maxDist=field7` (`ChannelSet3DAttributes(..., 360, 360, 100)`).

## 4. Research gates (Task 1)

`docs/research/p8d-ds3d-distance-pan.md`:

1. Ghidra импорт `dsound.dll`; через RTTI-строки/RecoverClasses найти
   vtables `CSw3dObject`/`CMultiPan3dObject` и функцию(и) пересчёта
   gain/pan; извлечь формулы и float/double константы (RVA, значения).
2. Сверить с Wine `sound3d.c` (формула и speaker angles).
3. Таблица-оракул (gain L/R): `minDist`, `1.5×min`, `2×min`, `maxDist`,
   `>maxDist`; углы `0°`, `+45°`, `+90°`, `135°`, `180°`, `−90°`.
   Для каждого числа — источник (dsound decompile / Wine).
4. Если Microsoft-формула не извлекается/расходится с Wine — STOP,
   зафиксировать факты в research/STATUS, не реализовывать догадку.

**Коррекции spec по итогам research:** если dsound использует другой
pan-закон/знаки, обновить §5 и D-123 до реализации.

## 5. Модель (целевая)

Единицы — мировые клетки; `z`: listener `1.5`, source `0`.

```
d3 = sqrt((sx-lx)^2 + (sy-ly)^2 + (sz-lz)^2)
gate: d3^2 > outer^2 -> gain 0
e   = clamp(d3, inner, outer)
e   = inner + (e - inner) * rolloff        // rolloff = 1
gain = (e <= inner) ? 1 : inner / e        // inverse distance
```

- `inner = field6` (minDist), `outer = field7` (maxDist).
- Базовая громкость: `vol_b * effect_volume` (P8c-followup) умножается на
  `gain`.
- `d>outer`: 0 (клиентский гейт совпадает с `maxDist`).
- На границе `d==outer`: `gain = inner/outer` (как DS3D clamp; гейт
  клиента включающий — уточнить в research).

Панорама (stereo, equal-power; точный знак/wrap — из research):

```
front = (0,-1,0), top = (0,0,1)
left  = front x top = (-1,0,0)
dir   = normalize(source-listener)
angle = signed angle(dir, front, top)      // 0 = front, +right
a     = clamp((angle + 90°)/180°, 0, 1)    // DS3D segment mapping
L = sqrt(1-a) * gain, R = sqrt(a) * gain
```

Ожидаемые точки: восток → right, запад → left, север/юг → center
(front/back-неоднозначность stereo); диагонали — equal-power. Если
dsound показывает иной front/back-знак — взять из research.

## 6. Архитектура и API

SDL-free; изменения только в `audio`, `tools/glgame`, тестах.

- `Mixer`:
  - `void set_listener(float x, float y, float z);` — фиксированные
    константы ориентации изо-режима (front/top) внутри `mixer` (или
    `Listener`-struct; выбор фиксируется в research/impl).
  - Старый `set_listener(x,y)` сохранить как `z=0` для существующих
    unit-тестов.
  - `Voice` positional: добавить `world_z`; `play_positional_stream(...,
    inner, outer, gain, float world_z = 0.0f)` — trailing default 0
    сохраняет существующие вызовы; attenuation/pan по §5; гейт 3D.
- `Ambience`:
  - `LvlEnvSound.z` пробрасывается в positional voice (сейчас теряется).
  - `update(float x, float y, float listener_z, bool day,
    std::uint64_t now_ms)` (вместо прежнего `update(x,y,day,now)`);
    `glgame` передаёт `listener_z=1.5f`.
- `glgame`: `camera_world_center_cells` → `update(center.x, center.y,
  1.5f, day, now)`.
- `outer` остаётся радиусом гейта; `inner` — minDist.

## 7. Тесты

Mixer (unit, reference table из Task 1):

- `d=inner` → gain 1; `d=2*inner` → 0.5 (−6 dB); `d=max` →
  `inner/max`; `d>max` → 0; `z` входит в `d` (listener z=1.5).
- pan: east → L≈0/R=1; west → L=1/R≈0; north/south → L=R=√0.5;
  NE/SE/SW/NW — по таблице (equal-power сумма `L²+R²=1`).
- `vol_b*effect*gain` не регрессирует.
- 2D `set_listener(x,y)` z=0 совместим с существующими тестами.

Ambience: существующие scheduler/volume/gate тесты остаются зелёными;
добавить `z`-тест: источник в `minDist` по xy, listener z=1.5 → gain
`inner/sqrt(inner²+1.5²)`.

Real/полный: `gl_assets_real_tests`, full `ctest` с `GL_GAME_DIR`;
`glgame --help` без изменений. Manual audible gate — пользователь:
mech заметно тише вдали, панорама east/west слышна.

## 8. Критерии приёмки

- Research: Ghidra RVA/константы + таблица; расхождений с Wine нет или
  задокументированы.
- Unit tables/scheduler/volume зелёные; full `ctest` 0 failed.
- `Mixer`/`Ambience` SDL-free; glgame `--help` без изменений.
- D-123; STATUS/PROJECT/research обновлены.
- Manual audible gate (пользователь) — не подтверждается агентом.

## 9. Риски / Open Questions

- Алгоритм Microsoft может отличаться от Wine; research-гейт обязателен.
- Speaker config на машине пользователя может быть surround; порт
  моделирует stereo. Если user-oracle требует surround — отдельный срез.
- Режим камеры 0/1 (`z=1.5`) в P8c остаётся unverified (место записи
  `+0x34` не найдено); при смене режима поведение изменится.
- Граница `d==outer` (включающий/исключающий гейт) — уточнить в research
  (в P8c `<=`; порт сейчас `<`).
