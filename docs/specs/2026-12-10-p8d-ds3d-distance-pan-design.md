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
- Wine reference `dlls/dsound/sound3d.c` (`DSOUND_Calc3DBuffer`) — **только
  кросс-проверка**: distance совпадает (`d = min + (clamp(d,min,max)−min)*rolloff`,
  `gain = min/d`); pan у Wine **другой** (equal-power `sqrt(1−a)/sqrt(a)`),
  MS использует tangent-закон (см. §4, §5). Заменять MS-закон на Wine нельзя.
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
   Для каждого числа — источник: **dsound decompile** (MS tangent law);
   Wine — только distance cross-check, не источник pan.
4. Если Microsoft-формула не извлекается/расходится с Wine — STOP,
   зафиксировать факты в research/STATUS, не реализовывать догадку.

**Корректировка spec по итогам research (rev.2, gate-escalation):**
первоначальная версия research подменила MS-pan на Wine equal-power — это
нарушение binding-гейта. Task 1 переделан: MS `CMultiPan3dObject` pan-закон
извлечён полностью (§5.3, §5.4) и §5/§7/D-123 обновлены под tangent-закон.
Wine остаётся только кросс-проверкой distance; pan у Wine отличается
(equal-power vs tangent, behind-source, `d>max`).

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

Панорама (MS `CMultiPan3dObject`; stereo `[−90°,+90°]` — допущение, §9).
Извлечено из `dsound.dll` (`FUN_510a610e`/`FUN_510a656d`):

```
front = (0,-1,0), top = (0,0,1), right = (1,0,0)
dx = sx-lx; dy = sy-ly                  // dz в панораму/near-field НЕ входит
x_ms = dx                               // right-компонента
z_ms = -dy                              // forward-компонента
azimuth = atan2(x_ms, z_ms)             // 0 = front, + = right
r = sqrt(x_ms^2 + z_ms^2)               // ГОРИЗОНТАЛЬНЫЙ радиус

if (|x_ms|<1e-5 && |z_ms|<1e-5) L=R=0.5            // 1/nSpeakers (центр)
else if (|x_ms|>=2.5 || |z_ms|>=2.5 || r>=2.5) w=1 // один проход
else { w = r/5 + 0.5; два прохода: (w,azimuth),(1-w,azimuth+π) }
```

Для двух спикеров `[−90°,+90°]` — тангенциальный закон:
`Δl=wrap(azimuth+90°)`, `Δr=wrap(azimuth−90°)`; `A`/`B` — `|Δ|`
negative/positive стороны; `t=tan((A/(A+B))·π/2)`;
`g_neg = w/(1+t)`, `g_pos = w·t/(1+t)`; `L,R = gain·g`.
Сумма `g_neg+g_pos = w` (constant-amplitude, **НЕ** equal-power).

Ожидаемые точки при `d=min`, `w=1`: front `L=R=0.5`; east `0/1`;
west `1/0`; north/south `0.5/0.5`; NE/SE `0.2929/0.7071`;
NW/SW `0.7071/0.2929`. Near-field (`r<2.5`) «размывает» источник на
противоположную сторону (напр. east, `r=1` → `w=0.7` → `L=0.3,R=0.7`).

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
- pan (MS tangent, `w=1`): east → L≈0/R=1; west → L=1/R≈0;
  north/south → L=R=0.5; NE/SE → L=0.2929/R=0.7071; NW/SW →
  L=0.7071/R=0.2929 (сумма `L+R=gain`, constant-amplitude, не equal-power).
  Near-field `r<2.5`: east `r=1` → `L=0.3,R=0.7`.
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

- MS pan-закон извлечён (tangent, §5) и **отличается** от Wine
  (equal-power). Wine — только кросс-проверка distance.
- **Допущение:** default stereo-геометрия `[−90°,+90°]`. MS берёт реальные
  углы из `SetSpeakerConfig` (листенер `+0xac/+0xb0`); surround-конфиг
  пользователя даст другие коэффициенты. Отдельный срез, если нужен.
- Near-field (`r<2.5`, два прохода) в исходнике активен при близком
  горизонтальном радиусе независимо от `minDist`; порт должен его
  реализовать (needed for parity, не только расстояние).
- world→listener mapping `x_ms=dx, z_ms=−dy` выведен из фиксированной
  ориентации; сам transform в слоты `+0xfc/+0x104` отдельно не
  дизассемблирован (derivation, не инструкция).
- Режим камеры 0/1 (`z=1.5`) в P8c остаётся unverified (место записи
  `+0x34` не найдено); при смене режима поведение изменится.
- Граница `d==outer`: MS при `d>max` мьютит, `d==max` даёт `gain=min/max`;
  клиентский гейт включающий (`<=`). Порт: `d<=outer` — включительно.
