# P5g — Visual LE_CastMagic: MDF format and EF_MAGIC lifecycle

Дата: 2026-11-27. Статус: research done (scoped to visual magic).

Источники:

- `GoldenLand.exe`, SHA-256 `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF`,
  ImageBase `0x400000` (`llvm-objdump -p`); декомпиляция Ghidra 12.1.4
  (`analyzeHeadless`, `ExportDecomp.java`).
- `Server.dll`, SHA-256 `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837`,
  ImageBase `0x14000000`; корпус `.local/decomp/server/decompiled.c`.
- `Client.dll`, SHA-256 `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16`,
  ImageBase `0x12000000`; корпус `.local/decomp/client/decompiled.c`.
- `Data/magic.pak`, SHA-256 `6A5B8A2F944D62DE45E97B783D9BC118AB8A124F27BB336E9830E894EED0015A`
  (258 записей, 97 `.mdf`).
- `Data/scripts.pak`, SHA-256 `25C2CF44DC3B45B6A1CC5CF0FF768EFA9B4B76032FA590BC99018E6DAA5AAB46`.
- Инструменты: `glpak.exe list/extract`, `glpak.exe decode-csx`,
  `py -3` (одноразовый парсер MDF), `llvm-objdump -d --x86-asm-syntax=intel`.

## 1. Скриптовые вызовы LE_CastMagic

Натив `LE_CastMagic` = ID `33554434` (`0x2000002`), арность 3, типы
`(3,0,0)` = `(string, int, int)`, возврат `0.0`
(`docs/research/p3-vm-natives-server.md` §5). В поставляемых `.cs`
ровно **7** вызовов, все — чисто визуальные `vis_*` в точке `(x,y)`:

| Файл | Вызов |
|---|---|
| `scripts/dialogs/l12_2.p234_nature_wizard.d234.age.cs` | `LE_CastMagic("vis_light", 342, 1152)` |
| `scripts/dialogs/l2_1/l0.p358_good_ghost.d358.age.cs` | `LE_CastMagic("vis_gods", 804, 531)` |
| `scripts/dialogs/scen2/l37_1_soul_1.age.cs` | `LE_CastMagic("vis_elementals", 1032, 729)` |
| `scripts/dialogs/scen2/l93_4.p286_belobog.d286.age.cs` | `LE_CastMagic("vis_light", 888, 1035)` |
| `scripts/dialogs/zlato_czen_1/l62.p114_volkodlak_human.d114.age.cs` | `LE_CastMagic("vis_dark", 624, 369)` ×3 |

Стат-эффектов персоны среди этих вызовов нет; продюсеры статов
(зелья/еда) закрыты в P5e/P5f, `LE_CastMagic` для них не используется.

## 2. Формат `.mdf` (подтверждён 97/97)

Загрузчик: `GoldenLand.exe` `FUN_00428928` (RVA `0x28928`) читает
`scripts\magic.scr`; для каждой записи `magic:` открывает `magic\%s.mdf`,
читает 4 байта magic (без проверки в декомпиляции) и 4 байта timeline в
`magicdef+0x12C`, затем 5 блоков через `FUN_0042841c` (RVA `0x2841c`).
Блок — структура `0xF18`; блоки лежат в `magicdef+0x134` (stride `0xF18`).

Раскладка файла:

```
0x00  char[4]  "MDF "
0x04  u32      timeline_ms  (максимум длительностей записей; magicdef+0x12C)
0x08  блок[5]:
        u32 count (0..5)
        count × record (stride 0x304)
...   u32 0x00000001 (трейлер; у всех 97 файлов)
```

Запись (`FUN_0042841c`):

```
+0x00 u32   \
+0x04 u32    |  7×u32; порядок чтения: +0x08,+0x00,+0x04,+0x0C,+0x10,+0x14,+0x18
+0x08 u32    |
+0x0C u32    |
+0x10 u32    |
+0x14 u32    |
+0x18 u32   /
      u32 len + bytes   startsprite   (хранится в +0xEC len / +0xF0 chars)
      u32 len + bytes   commonsprite  (хранится в +0x1F4 len / +0x1F8 chars)
      u32 key_count
      key_count × { 10×u32, stride 0x28; порядок чтения:
                    +0x08,+0x0C,+0x14,+0x24,+0x18,+0x04,+0x10,+0x1C,+0x20,+0x00 }
```

Дополнительно `FUN_0042841c`:

- `record+0xE8 = (последний символ commonsprite == 'x')` (CSX vs BMP);
- `record+0x2FC = 0`, `record+0x300 = 0` — runtime-указатели на загруженные
  спрайты (back/front);
- `key_count` читается в `record+0xE4`.

Загрузка спрайтов — `GoldenLand.exe` `FUN_004296dc` (RVA `0x296dc`):
для каждого блока/записи первый спрайт (`startsprite`, `record+0xF0`)
грузится в `record+0x2FC` только если строка непустая (5-й арг `0`), второй
(`commonsprite`, `record+0x1F8`) всегда грузится в `record+0x300`
(5-й арг = `record+0xE8`). Вызов
`FUN_00406ca8(obj, "magic/bitmap/%s", palette DAT_0046d8a0, key 0xff00ff, csx_flag)`.

Абсолютные смещения (экземпляр magic def): блоки `+0x134`, счётчик блока
`block+0xF14` (= `magicdef+0x1048` при нулевом блоке), запись stride `0x304`,
до 5 записей в блоке.

## 3. Семантика блоков и записей

- 5 блоков = слои. Для всех `vis_*` используются **блок 2 (back)** и
  **блок 3 (front)**; имена CSX `*_b`/`*_f` совпадают.
- `record+0x08` = число кадров в CSX-листе: `image_height / frames` всегда
  целое (примеры: `1568/14=112`, `3270/15=218`, `3600/15=240`,
  `4320/18=240`).
- `record+0x18` = длительность записи (мс); `timeline` = максимум по файлу.
- `record+0x00`, `record+0x04` = x/y оффсет в пикселях (int32; бывают
  отрицательные).
- `key[0]+0x04` (float) = задержка кадра (мс).
- `key[1]+0x24` = число проигрываемых кадров; `key[1]+0x00` = длительность.
  Проверка: `key[1]+0x24 * key[0].float == record+0x18` для всех `vis_*`.
- `key[1]+0x14 = 8`, `key[0]+0x14 = 128` (у `dark_f_effect` — 256).
  Интерпретация `key[0]+0x14` — см. §7 (Open Questions): opacity либо
  render mode; в P5g принята opacity (D-118), проверяется manual-гейтом.
- Кадр 0 CSX-листа пустой: у `visualization/light_b.csx` (`150x1568`,
  14 кадров по 112 px) кадр 0 не содержит непрозрачных пикселей, кадры
  1..13 — анимация (13 = `key[1]+0x24`). Т.е. играются кадры
  `1..key[1]+0x24`.

## 4. Данные `vis_*`

| magic | timeline | блоки (count) | записи |
|---|---|---|---|
| `vis_light` | 1000 | `[0,0,1,1,0]` | b2 `visualization\light_b.csx` 150×1568, f8=14, dur 1000, off 0/−10, delay 76.923, f14=128, keys 13 |
| | | | b3 `visualization\light_f.csx` — то же |
| `vis_gods` | 900 | `[0,0,1,1,0]` | b2 `gods_b.csx` 150×3270, f8=15, dur 900, off 0/−26, delay 64.2857, f14=128, keys 14 |
| | | | b3 `gods_f.csx` — то же |
| `vis_elementals` | 910 | `[0,0,1,1,0]` | b2 `elementals_b.csx` 240×3600, f8=15, dur 910, off −8/−14, delay 65.0, f14=128, keys 14 |
| | | | b3 `elementals_f.csx` — то же |
| `vis_dark` | 1150 | `[0,0,1,2,0]` | b2 `dark_b.csx` 150×3600, f8=15, dur 900, off 0/−40, delay 64.2857, f14=128, keys 14 |
| | | | b3 rec0 `dark_f_effect.csx` 320×4320, f8=18, dur 1150, off −12/−95, delay 50.0, f14=256, keys 17 |
| | | | b3 rec1 `dark_f.csx` 150×3600, f8=15, dur 900, off 0/−40, delay 64.2857, f14=128, keys 14 |

У всех четырёх `vis_*` `startsprite` пуст, поэтому рендерится только
`commonsprite` (проверено по извлечённым файлам).

`scripts/magic.scr` (текстовый, извлечён `glpak extract`) для этих
записей: `time_apply` 800/700/800/800, `enclosed_space 1`,
`play_mode "SIMPLE"`, `type_flags FMT_IS_EFFECT`. `time_apply`
(поле `magic def +0x108`) — время применения игрового эффекта, не
время жизни визуала, см. §5.

## 5. EF_MAGIC: спавн и время жизни

- `Server.dll` `LE_CastMagic` (`RVA 0x3FEB8`) вызывает
  `FUN_14034228(level, name, 0,0,0, x, y, 0,0)` (RVA `0x34228`), затем
  `FUN_14034064` (RVA `0x34064`) создаёт сущность типа 4 (`EF_MAGIC`,
  `entity & 0x3E == 4`).
- `FUN_140226c8` (RVA `0x226c8`): `entity+0x158` = magic instance,
  `+0x160 = instance+0x128` (массив 5 блоков), `+0x1A0` = `instance+0x114 != 0`.
- `FUN_1402272c` (RVA `0x2272c`): `+0x30/+0x34` = source, `+0x18/+0x1C` =
  target; при `speed_correcting != 0` пишет `[instance+0x128+4] =
  distance*speed` и `record+0x50` (время анимации записи).
- `FUN_14022848` (RVA `0x22848`): `elapsed = now - +0x15C`;
  когда `[instance+0x128+4] <= elapsed` → `+0x150=1`,
  `+0x154 = now + (DAT_1407fa98+0x8C)`, затем по `+0x154 < now` сущность
  удаляется. `DAT_1407fa98` — конфиг `zombie_time` (default 3000 мс).
  Для `vis_*` `speed_correcting = 0`, поэтому
  `[instance+0x128+4] = timeline` (u32 из `MDF+0x04`).
- Итог: визуал живёт `timeline` мс, затем сущность ещё `zombie_time`
  (3 с) до удаления; что рисуется в этот хвост — см. §7.
- EF_MAGIC в сейв не пишется (writer `& 0x3A` отсекает тип 4,
  `docs/research/p2-15b1-save-entities.md`).

## 6. Магия как система (вне scope P5g)

`scripts/magic.scr` (поля: `time_apply`, `enclosed_space`, `aimed_cast`,
`rt_mode`, `speed_correcting`, `play_mode`, `radius_damage`, `source_y`,
`destination_y`, `need_trace`, `type_flags`, `ai_one_apply`, `school`,
`base_AP/k_AP/base_EP/k_EP`, `special:`-блоки) разбирается
`GoldenLand.exe` `FUN_00428cb8` (RVA `0x28CB8`) в поля magic def
(`+0x108` time_apply, `+0x10C` flags, `+0x110` type_flags, `+0x114`
radius_damage, `+0x118` school, `+0x11C` speed_correcting, `+0x120`
source_y, `+0x124` destination_y, `+0x4CB0..` AP/EP). Это геймплей
магии (урон/лечение/стоимость), не визуал; в P5g не реализуется.

## 7. Open Questions / непроверенное

1. `key[0]+0x14` (128/256): opacity, scale или render mode. В P5g
   принята opacity (`min(255, value)`), проверка — manual-гейт.
2. Точная якорность спрайта: в P5g принят bottom-center в точке
   `(x + record+0x00, y + record+0x04)` (мировые пиксели, как у
   сущностей), проверка — manual-гейт.
3. Порядок отрисовки block2/block3 относительно статиков, персон, масок
   и HUD: в P5g — block2 после статиков/анимаций, до персон; block3
   после персон/героя, вне масок. Проверка — manual-гейт.
4. Поведение в `zombie_time` (3 с) после `timeline`: в P5g каждая
   запись не рисуется после своего `duration_ms`; эффект остаётся в
   runtime до `timeline + zombie_time`, затем удаляется. Проверка —
   manual-гейт.
5. Семантика остальных полей key-записей (кроме кадров/задержки/альфы)
   для `vis_*` не используется; для других типов магии — будущие
   подпроекты.
6. Блоки 0/1/4 и не-`vis_*` магии (fireshield/firestorm/geizer и т.д.)
   в P5g не рендерятся.
