# P1-12b — mask overlay index fix design

Дата: 2026-12-14. Статус: approved (пользователь сообщил о баге на l6_2_2).

Bugfix к P1-12a/A8: на `l6_2_2` открытая дверь (`door_to_holl`) визуально
неверна/частична. Root cause: у масок есть дубликаты `number` (72×2, 68×2,
5×5, 29×2) с разными `(x,y)`; `draw_rect_masks` ищет overlay **по `number`**
и берёт первый, поэтому `door_to_holl` (mask index 67, number 72,
x=1098,y=1170) получает overlay другой двери (index 60, number 72,
x=1912,y=800) → маска не перекрывает клетку/рисуется частями. Это
pre-existing A8-баг, всплывший на дверях.

## 1. Fix

- `LevelMask.index` — исходный индекс в `lvl->masks` (loop index).
- Loader: `for (std::size_t i = 0; i < lvl->masks.size(); ++i)`, `object.index = i`.
- `MaskOverlay.index`; при сборке `masks_` сохранять `mask.index`.
- `draw_rect_masks`: выбирать overlay по `candidate.index == index`
  (где `index = (*cell)[sub].mask`), не по `number`. Alt-текстура остаётся
  на конкретном entry (уже per-LevelMask).
- Уникальные номера — поведение не меняется (index↔number 1:1).

## 2. Tests

- Real `l6_2_2`: для каждого непустого subcell `mask_cells` индекс
  `(*cell)[sub].mask` присутствует в `level.masks` как `index`; у number 72
  два разных `index` (60 и 67) с разными `(x,y)`.
- Unit/app draw не тестируется напрямую (SDL); manual visual gate
  (пользователь): `l6_2_2` `door_to_holl` открытая дверь рисуется в своей
  точке; закрытые двери — alt.
- Full `ctest`.

## 3. Deliverables

- `src/game/include/gl/game/level.hpp`, `src/game/src/level_loader.cpp`,
  `src/app/include/gl/app/level_screen.hpp`, `src/app/src/level_screen.cpp`,
  `tests/assets/test_level_loader.cpp`.
- Matrix P1-12 note; STATUS fix section; D-144.
- Spec/plan.

## 4. Риски

- `masks_` пропускает failed маски → index обязателен (уже).
- Alt chunk-granularity остаётся (отдельный residual); этот фикс — про
  duplicate-number overlay.
