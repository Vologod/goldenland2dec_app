# P0-7 — CSX transparency index fix + repro test design

Дата: 2026-12-13. Статус: approved (пользователь, 2026-12-13).

Закрытие P0-7 из P0–P1 parity audit (D-138): расхождение transparent-index
CSX. Research: `docs/research/parity-audit-p0-p1-2026-12-13.md` §3.
Решение: **D-139**.

## 1. Root cause (verified)

`Client.dll` `0x12006cb4`:
```
idx = 0; loop i=[0..color_count):
    if palette[i] == transparent_color { [obj+0xc2] = i; return 1 }
// no match: does NOT write [obj+0xc2]; returns 0
```
Свежий объект даёт `+0xc2 = 0`. Порт `src/assets/src/csx.cpp:36-42`:
```
transparent_index = transparent_bgr & 0xFF;   // fallback 255 для tc=0x00ff00ff
for i = color_count-1 downto 0: ...           // highest duplicate
```
Расхождение: fallback на miss (255 vs 0) и направление поиска дубликата
(highest vs first). Corpus (audit): `transparent_index` отличается в
257/19704, RGBA — 203/19704.

## 2. Scope

Входит:

- Fix `decode_csx`: `transparent_index = 0`; ascending первый полный
  `u32` match; на miss остаётся 0; убрать `& 0xFF`/descending.
- Обновить unit-тесты `tests/assets/test_csx.cpp` (старый fallback/dup
  пинят неверное поведение) + новые кейсы no-match→0, ascending-first.
- Repro real-test (быстрый header/palette-only sweep, гейт `GL_GAME_DIR`):
  total/absent/duplicates CSX + примеры из аудита; фиксирует counts и
  проверяет `transparent_index` (0 / first).
- Docs: matrix P0-7 → verified; STATUS закрыть P0-7 и CSX-часть
  P0-7-repro (loader sweep 247/175 — отдельный follow-up); research P0-7
  обновить; D-139.

Не входит:

- P1-10 loader/asset sweep reproducibility (247/175) — отдельный follow-up.
- RLE/limits/CSX frames (P0-8/P0-9/P0-19).
- P1-3 animation mapping.

## 3. Fix

`src/assets/src/csx.cpp`, заменить блок transparent-index:

```cpp
image.transparent_index = 0;
for (std::size_t i = 0; i < image.palette_bgr.size(); ++i) {
    if (image.palette_bgr[i] == transparent_bgr) {
        image.transparent_index = static_cast<std::uint32_t>(i);
        break;
    }
}
```

## 4. Тесты

Unit (`test_csx.cpp`):
- `fallback outside the palette`: ожидать `transparent_index == 0`,
  `indices == {0}`; RGBA (0,0,0,0).
- `duplicate palette`: ожидать первый индекс (1), не 2.
- Добавить: tc отсутствует, `palette[0] != tc` → 0; tc дублируется →
  первый индекс.
- Существующие уникальные-match кейсы не меняются.

Real (`tests/assets/test_csx_real.cpp`, `gl_assets_real_tests`):
- Пройти все `.csx` (non-empty), разобрать header (color_count, tc,
  palette), посчитать `total/absent/duplicates`; ожидаемо
  `19704 / 252 / 5` (audit). Если fixed-rule даёт иные counts — записать
  фактические и разобраться до пина.
- Decode 4 аудит-примера (`engineres/gpanel/anim/bar_ap.csx`,
  `engineres/interface/console_fon.csx`,
  `levels/pack/l10_1/bitmaps/minimap.csx`,
  `levels/pack/l10_1/bitmaps/static/static_0.csx`) → `transparent_index==0`.
- Найти один файл с дубликатом tc (из sweep) и проверить первый индекс.
- Гейт `GL_GAME_DIR` (skip 77 без него).

Тяжёлый существующий full-decode тест (`test_real_data.cpp`) не меняем.

## 5. Deliverables

- `src/assets/src/csx.cpp`; `tests/assets/test_csx.cpp`.
- `tests/assets/test_csx_real.cpp` + `tests/assets/CMakeLists.txt`.
- `docs/research/parity-audit-p0-p1-2026-12-13.md` (P0-7 fixed note),
  `docs/research/parity-matrix.md`, `docs/STATUS.md`, `docs/DECISIONS.md`
  **D-139**.
- Spec/plan.

## 6. Критерии приёмки

- Unit: no-match→0, duplicate→first, unique unchanged; зелёные.
- Real: counts `19704/252/5` (или фактические, объяснённые) и примеры →
  `transparent_index==0`; гейт 77 без `GL_GAME_DIR`.
- Full `ctest` с `GL_GAME_DIR` зелёный (включая тяжёлый CSX sweep).
- Matrix P0-7 verified; STATUS backlog P0-7/P0-7-repro(CSX) closed; D-139.
- Docs UTF-8 `nul=0`/`bom=False`; production-код меняется только в
  `csx.cpp`/CMake теста.

## 7. Риски

- Ctor zero-init оригинала unverified (audit residual); порт явно ставит
  0, что совпадает с наблюдёнными 252 файлами. Записать как residual.
- Counts могут отличаться от audit (temp-harness); пинить фактические и
  объяснить.
- Тяжёлый full `ctest` (~26 мин) — один раз в closure.
