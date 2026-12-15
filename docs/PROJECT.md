# PROJECT — Goldenland 2: Android Port

Живой план проекта. Обновляется после каждой задачи.

## Репозиторий

`https://github.com/Vologod/goldenland2dec_app` (ветка `main`).
Ассеты игры в репозиторий не попадают.

## Цель

Нативный порт **«Златогорье 2» v1.3** на Android с полной одиночной кампанией.
Базовая платформа — C++20 + SDL2. Логика реконструируется по `Client.dll`/`Server.dll`
и документации форматов; данные игры используются оригинальные, во время выполнения.

## Целевая игра

- Каталог: `I:\Games\Златогорье-2`
- `GoldenLand.exe` + `Client.dll` + `Server.dll` (v1.3, патчи `*.update.3.pak`)
- `protect.dll` — пустой файл; StarForce не используется.
- Подробности сборки и хэши: `docs/research/00-game-build.md`.

## Не-цели

- Распространение ассетов игры.
- Обход DRM/StarForce.
- Запуск оригинальных бинарников (это отдельная, не выбранная стратегия).
- Мультиплеер в первой версии (граница клиент/сервер сохраняется на будущее).

## Выбранный подход

**Чистая реконструкция движка на переносимом C++20 + SDL2.**
Переиспользуются оригинальные данные (`.pak`, `.scr`, `.cs`, `.csx`, `.sdb`, `.itm`, уровни),
поведение сверяется с оригинальной игрой на Windows как с эталоном (oracle).

Альтернативы (отклонены): сборка машинного декомпила «как есть»; гибрид с эмуляцией x86 DLL.
Полное обоснование — в `docs/specs/2026-10-19-goldenland2-android-port-design.md`.

## Декомпозиция

Статусы: `[ ]` не начат, `[~]` в работе, `[x]` готов.

| # | Подпроект | Результат | Зависит от | Статус |
|---|---|---|---|---|
| P0 | Ассеты и форматы | библиотека `gl_assets` + CLI `glpak`: VFS/PAK/zlib, CSX, SDB, ITM, BMP; unit + real-data тесты; 4 обязательных архива распакованы и сверены, остальные — по FAT | — | `[x]` (P0-7 fix pending) |
| P1 | Рендер изометрии и уровень | SDL2-рендер реальной локации, камера, анимации | P0 | `[~]` Tasks 1–8: platform, LVL, LAO/SEF, CSX frames, LevelLoader, background, statics/animations, camera/input, debug overlay, screenshot. P1 automated acceptance passed; manual desktop pass pending. Android/touch — P1b |
| P2 | Ядро движка | цикл, `.ini`, консоль/команды, save/load, состояния | P0 | `[~]` P2a/P2b/P2c приняты; **P2-15a save payload research done 2026-11-12: verdict `implementable` (см. `docs/research/p2-15a-save-payload.md`)**; **P2-15b save load first increment done 2026-11-12 (D-066): decode 28/28, `--dump-save`, `--load-save`/Continue, атомарный rollback при ошибке уровня; write path отсутствует (as of D-066)**; **P2-15b1a save entities parser done 2026-11-14 (D-070): `BT_ENTS` type map `{2,8,16,32}`/terminator 1, `BT_PNAME`, `BT_RGINF` 36 B parsed in every tail section (2599/2599 exact, histogram `{2:14507,8:354,16:12090,32:2591}`), `--dump-save` entities/pnames/latch; no restore**; full P2-15b/P2-15c — впереди; **P2-9a/b tick done 2026-11-13 (D-068): port uses the original 28 ms gate (`trunc(1000/35)`), at most one tick per host frame, no catch-up/clamp, one simulation step per tick, headless 16 ms frame schedule; residuals U1 host frame time, pause/gate (port choice), config plumbing**; P2-15b2 BT_VARS globals done (2026-11-16, D-075: overlay over zlato_vars.scr, 26,191 vars 0/N, unknown names added); P2-15b3 BT_TRIBE matrix done (2026-11-16, D-076: 234×234 stored, relation API default 2, 28/28 0 mismatches); P2-15b4a BT_DIARY/BT_HSTRY research done (2026-11-16, D-077: verdict scoped; framing parser b4b implementable, 0x58/ring semantics blocked); P2-15b4b DIARY/HSTRY framing done (2026-11-16, D-078: 1,013 entries/4,855 blocks/sparse 0, HSTRY 40 slots, raw preserved); P2-15c1 save container writer done (2026-11-16, D-079: encode+decode-equality 28/28, deterministic; no file write); P2-15c2 typed VARS/TRIBE encoders done (2026-11-16, D-080: 28/28 body byte-equality); P2-15c4a snapshot save write done (2026-11-16, D-081: explicit-path write, header patch, E2E parse); P2-15c4b save slots/game_save done (2026-11-16, D-082: --save-dir, --write-save-slot, console game_save, temp-dir E2E); P2-15c3a save write-back research done (2026-11-17, D-083: hybrid verdict; raw for unmodeled domains, full inverse for HERO containers/selected BT_ENTS+PNAME/tail dictionary/level id; blocked calendar+RGINF latch+live VARS wiring; decomposition c3b..c3g); P2-15c3b HERO live write done (2026-11-17, D-084: raw-carry SaveItemRecord/encode, HeroSaveBody parse/encode 28/28 byte-identity, item 1,599/115,405 round-trip, InventoryItem raw+5-word mods, game adapter, ITM modifier mapping 741/741); P2-15c3c selected tail live write done (2026-11-18, D-085: type-2 inverse 14,507/14,507, tail sections 2,599/2,599, raw-carry matched/dead/type 8/16/32, PNAME, RGINF latch, c0/c1 live + c2 raw, new append); P2-15c3e multi-level tails/BT_INFO level id done (2026-11-18, D-086: BT_INFO encoder 28/28, tail section entry parser, upsert, current-level switch, encode→parse level switch/add-level); P2-15c3f live save integration done (2026-11-18, D-087: apply_live_save wires HERO/tail/VARS/RGINF latch into --write-save/game_save, E2E parse, full ctest 19/19); P2-15c3g game calendar research done (2026-11-19, D-088: 8-word datetime layout, 1-based save, Gregorian calendar, clock contract, 60x rate inferred, interval/latch; decomposition c3g1/c3g2/c3g3); P2-15c3g1 calendar model done (2026-11-19, D-089: Gregorian add/advance 60x, speed/pause, weekday day-carry); P2-15c3g2 live time wiring done (2026-11-19, D-090: BT_INFO time + RGINF datetime from GameCalendar, glgame frame advance/rollback); P2-15b4c diary record research done (2026-11-19, D-091: header map key/count/flags/text id/2 datetimes 1013/1013, record payload blocked; decomposition b4c1/b4c2/c3d); P2-15b4c1 diary payload research done (2026-11-19, D-092: record = host-object snapshot with stack/process pointers, static map blocked; next host journal object/live diff); P2-15b4c2 diary header model done (2026-11-19, D-093: DiaryEntry/key/count/flags/2 datetimes/raw blocks, 1,013 entries, full ctest 19/19) |
| P3 | Скрипт-машина | CS-байткод VM, AgeScript, диалоги, SDB | P2 | `[~]` P3a принята: `.cs` parser, VM + globals, dialog flow + native registry, tools `glpak disasm-cs` / `glscript`, automated acceptance (11/11, 555/555 `.cs`); final hardening: eval budget, assign type coercion, opcodes `1/3..5/12/13/19/20`, sticky errors. P3a/P3c приняты: CS VM + dialogs + SDB + TTF (manual UI gate пройден 2026-10-21). **Phase 1a (VM parity + native dispatch) done 2026-11-06:** VM сверена с `Server.dll` (D-049; `P3-4` verified, `P3-5`–`P3-8` partial), `NativeRegistry` 65/65 + `GameScriptHost` в `glgame`/`glscript`; supported 34/65 (`Exit`/`Signal`/`Console`/`Cmd`/`D_PlaySound` + `RS_GetPersonParameterI`/`RS_SetPersonParameterI`/`RS_GetPersonSkillI` + `RS_TestPersonHasItem`/`RS_GetItemCountI`/`RS_GetMoney` + `RS_PersonAddItem`/`RS_PersonRemoveItem` + `RS_PersonTransferItemI`/`RS_PersonTransferAllItemsI` + `RS_PassToTradePanel`), vm_internal 3, unsupported 28; 28 unsupported требуют lifecycle/party/остаток inventory/quests/time/world, 3 vm_internal — внутренние ID VM (Phase 1b); **Phase 1b1 (person parameters) done 2026-11-06:** `PersonRuntime` 12 параметров с per-parameter presence + `parse_hero_stats` (`BT_HERO` stat-блок, Hero skills `0x02C+4*id`), D-050, полный `ctest` 18/18. **Phase 1b2a (Hero inventory queries) done 2026-11-06:** `ItemNameIndex` (`tech_names.sdb`) + `InventoryRuntime` (Hero `BT_HERO` container `0x10`, money = type 18), real boat trader/`l1_1`, D-051, полный `ctest` 18/18. **Phase 1b2b1 (Hero inventory mutations) done 2026-11-06:** mutable `InventoryRuntime` add/remove (`ItemTemplate` type/flags/style/max_stack из ITM, money через `MON_1_0_1`), live overlay, real gypsy Remove money `43875→41075`/`122008→119208`, D-052, полный `ctest` 18/18. **Phase 1b2b2b (core NPC `.inv` loot) done 2026-11-08:** `InvTable`/`parse_inv`/`load_inv` (238/238 files, 11 543 items, 362 four-number skips), `NpcLootGenerator` (`FUN_1404b1c0`, two passes, main `+0x10`, hot `+0xc` RNG-only), NPC main containers in `InventoryRuntime` generated at level load in SEF order before `LevelSimulation` with the same `MsvcRandom`; real `l1_1` oracle 174/218/323, D-055, full `ctest` 18/18; restock blocked (RNG-desync); specials research 2026-11-10 implementable scoped (1b2b2c). **Phase 1b2b3 (inventory transfers) done 2026-11-08:** `InventoryRuntime::transfer_item`/`transfer_all` (Hero/NPC main; merge by item id, new dest records from ITM, slot order), `RS_PersonTransferItemI`/`RS_PersonTransferAllItemsI` supported (15/65), real P387 dialog test, D-056, full `ctest` 18/18. **Phase 1b2b4a (read-only trade overlay) done 2026-11-09:** `RS_PassToTradePanel` (`0x700000D`) supported (16/65), pass-1 `entity+0xC` as NPC trade list, read-only `TradeOverlay` (NPC/Hero items, two money, filters, scroll, exit), D-057, full `ctest` 19/19; buy/sell/trade mutations outside scope. **Phase 1b2b4b (trade transactions) done 2026-11-09:** `TradePrice` + whole-stack `buy_trade`/`sell_trade`/`exchange_trade` (net money, atomic errors), staging/Exchange UI, `glgame` hooks (`--trade-buy/--trade-sell/--trade-exchange`), D-058, full `ctest` 19/19; trade-нативы `0x5000006`/`0x5000007`, restock и save — вне scope; specials implemented (D-060); live gates historical: были OPEN → `partial`, закрыты 1b2b2f/D-064 (`items 22/22, mods 14/14, mismatched 0/0`). P4 NPC lifecycle/AI further work pending |
| P4 | Персонажи/AI/триггеры | `.prs/.ssh/.inf`, поиск пути, встречи | P3 | `[~]` P4a принят (16 NPC `l1_1`, PAD/SEF, automated + manual). P4b принят (маршруты/`_go`, `LevelSimulation`). P4b2 (коллизии/pathfinding): Tasks 1–5, `WalkGrid` из LVL (слово первой записи чанка, `relief|sound<<16`, биты 8..11, column-major; `l1_1` 18028/51520 заблокировано; сверка с live-сеткой 0/51520), LOS + A*, occupancy/обход NPC, `--walkable-overlay`; **automated acceptance passed** (15/15, 413 case / 466 027 assertions, `gl_game_tests` 41 / 462 766); **manual desktop gate passed; P4b2 принят** (2026-10-22). Аудит паритета P0…P4b2 выполнен (D-029); A1 (RNG) переоткрыт/заменён D-053 (D-030 superseded; RNG-паритет реализован 2026-11-08 (D-054); stream не непрерывен между уровнями), A2 (индексы маршрутов, D-031), A3 (RANDOM, D-032), A4 (STAY/STAY_ROTATE, D-035), A5 (скорость/тайм-база, D-033; **tick now 35 Hz gate 28 ms/one tick per frame, D-068**) и A6 (occupancy — только текущие тайлы, D-034) закрыты/narrowed 2026-10-23. A4: `STAY` возвращается к spawn и не блуждает; `STAY_ROTATE` вращается на месте с оригинальной turn-задержкой `max(1,((go_delay_ms-17)/3)*2)` (C2/D-068; `anim_word0` identity U-C1), `can_move` больше не форсится в `false`. A6: резервирования удалены, 110/110 P692-abort — текущая клетка `oficer1`, остаток corner clipping (порог не ослаблялся). A7 (Y-sort): статики/LAO до динамических сущностей; `EF_PERSON` — по Y, затем X; тени (проход 2) и тела (проход 7) по общему порядку; PAD-анкоры и полная ячейка кадра; D-036. По `Shot0001` выявлено перекрытие персонажа перилами статика — это cell mask (`ApplyCellMask`, `BLK_MDSC`, `r_masks_*`), не Y-sort; **A8 реализован** (D-037): `LevelMask`, `compose_mask_foreground`, merge масок в Y-проходы, `glview --camera-x/--camera-y/--place-person/--no-masks`; `mask_45` 182090 px. P4c — клик → диалог: Tasks 1–8, hero (spawn на первом walkable entrance, путь, AABB, маркер 20 px), hit-test по PAD-кадру, `dialog_script_path`, `DialogOverlay` поверх уровня, `glgame --click-npc/--click-world`; real `l1_1` `L1.P621_Svet_3CircusWorkerV` (индекс 13 из `Level::persons`, не сырой SEF) → диалог `scripts/dialogs/l1_1/l1.p621_svet_3circusworkerv.d621.age.cs`, `answers=2`, непустой текст; moving NPC `L0.P678_citizen4`/`L0.P7_Kolbasens_Rodstvennik1` также открывают диалог; клик целится в текущую клетку `PersonMovement`, ретаргет при движении, ПКМ/недостижимая цель/non-talkable и приоритет ввода overlay — D-039; **automated acceptance passed** (`glgame_screenshot_tests` 20/20 / 391 assertion; полный ctest 17/17, 865.27 s); **manual desktop gate PASSED 2026-10-24 — P4c принят**. Ограничения: hero-маркер вместо PAD Вертаса, AABB вместо 6-осевой формулы `CanInteract`, server `0x12`/`OpenDialog` и точный визуал Вертаса вне P4c. **Phase 1b2b2a (2026-11-07):** NPC `.inv` loot research — алгоритм восстановлен, полный паритет `blocked` (specials `DAT_14088df4` + shared RNG, `BT_RGINF`, `+0x26c4`, stacking, live-оракул); RNG-паритет follow-up **D-053** (seed `timeGetTime` + truncation) необходим, но недостаточен и затрагивает движение/`STAY_ROTATE`/лут. **P4 RNG parity (2026-11-08, D-053/D-054):** `MsvcRandom` приведён к `Server.dll` — `range` truncation `lo+trunc(((hi-lo)+0.99999)*rand/32767)`, `coin` — float; production seed — `steady_clock` ms, `--seed` override в `glgame`/`glview`, тесты пинят seed 1; movement/`STAY_ROTATE` ожидания пересчитаны; anti-livelock guard — port-side (D-054). Ограничения: `timeGetTime` недетерминирован, RNG-поток не непрерывен между уровнями, NPC-loot specials implemented (D-060); live gates historical: были OPEN (1b2b2d), закрыты 1b2b2f/D-064 (`items 22/22, mods 14/14`). |
| P5 | Игровые системы | параметры/скиллы, инвентарь, магия, бой | P4 | `[~]` P5a save→outfit **accepted 2026-11-04** (Tasks 1–4): `decode_save_body`/`parse_hero_equipment` (BT_HERO equipped, all items), `parse_herowear` + `resolve_hero_outfit` (item id→TECH→group, set A, naked fallback), `LevelScreen::apply_hero_outfit` без reload, `glgame --equip-save`/меню. Real slot0/slot2 0/N, full ctest 17/17 (1016.00 s), manual visual gate PASSED; set A/B switch риск вне P5a. P5b1 read-only inventory UI **implemented 2026-11-05** (Tasks 1–5): `parse_hero_inventory` (3 контейнера), `ItemCatalog` (`lit_names`/`descriptions`/icons), `visible_inventory`/эксклюзивные фильтры, `InventoryOverlay` (letterbox 1024×768, bottom/hot/puppet, панель D-045, native-size icons), `glgame --inventory`/`I`; real slot0/slot2, полный ctest **18/18** (1278.27 s); manual gate PASSED; paper-doll overlays → P5b2. **Phase 1b2a (2026-11-06):** read-only Hero inventory query runtime (`ItemNameIndex` + `InventoryRuntime`, D-051). **Phase 1b2b1 (2026-11-06):** mutable Hero inventory + `RS_PersonAddItem`/`RS_PersonRemoveItem` (add/remove/stacking по `Server.dll`, live overlay, D-052). **Phase 1b2b2b (core NPC `.inv` loot) done 2026-11-08:** `parse_inv` + `NpcLootGenerator` (`FUN_1404b1c0`) + NPC main containers generated at level load; real `l1_1` 174/218/323; D-055; restock blocked; specials implemented (D-060); historical: live gates были OPEN → `partial`, закрыты 1b2b2f/D-064, D-059; **Phase 1b2b2d (specials implementation) done 2026-11-10:** `specials.scr` parser + `SpecialEngine` R4–R10 in production `glgame`, `ItemTemplate::mod_count` from ITM effects, `--no-specials` mode; historical: live FPU-CW/NPC-mod gates были OPEN → `partial`, NPC-mod oracle закрыт 1b2b2f/D-064, D-060. **Phase 1b2b3 (inventory transfers) done 2026-11-08:** Hero/NPC main `transfer_item`/`transfer_all` (merge by item id, ITM fields, 15/65 natives), real P387 dialog, D-056. **Phase 1b2b4a (read-only trade overlay) done 2026-11-09:** pass-1 `entity+0xC` retained as NPC trade container, `TradeOverlay` (NPC/Hero rows, two money, filters, scroll, exit), `RS_PassToTradePanel` supported (16/65), D-057. **Phase 1b2b4b (trade transactions) done 2026-11-09:** `TradePrice` (PC=53/double — superseded by D-062: binary32/PC=24), whole-stack `buy_trade`/`sell_trade`/`exchange_trade` (net money, atomic errors), staging/Exchange UI, `glgame` hooks (`--trade-buy/--trade-sell/--trade-exchange`), D-058, full `ctest` 19/19; modifier-цены: defs = `specials.scr`/shared manager (структурно раскрыто; live CW open), `gv_addon`/perks unsupported; restock blocked; specials implemented (D-060); historical: live gates были OPEN → `partial`, закрыты 1b2b2f/D-064. **Phase 1b2b2e (specials live parity) 2026-11-11:** live capture (`rng_state=0xad5bd7cd`, `loot_level=2`) подтвердил inherited ITM effects и SEF-порядок 1:1; specials и `TradePrice` переведены на binary32 (`assume_x87_single`, live CW `0x007F` = PC=24/RC=nearest), D-062; NPC oracle was `items 1/49, mods 0/21` — **historical `partial`**; закрыто 1b2b2f/D-064 (`items 22/22, mods 14/14, mismatched 0/0`); Stage 2b merge/window закрыт D-063 (full `ctest` 19/19), residual RNG phase закрыт 1b2b2f/D-064; Stage 4 (price CW) закрыт 2026-11-12/D-065 (`price=0x007F`). P5b2-1 paper-doll wear overlays done 2026-11-24 (`CharacterOverlay` draws `Item::puppet_name` sprites, anchor (5,622), accessory half-canvas, active set A/B; inventory layer P5b1 follow-up; manual gate open). P5c2/3+crit combat values done 2026-11-25 (D-113: `game/combat_stats` computes original Client.dll formulas from `HeroStats`+equipment+ITM, attributes after equipment stat modifiers; sheet combat fully modeled and **matches the original screenshot** (damage 6/6, armor/weight/AP/crit/accuracy, resistance 12/12, immunity 6/6, primary attributes after equipment modifiers + 30 cap); active set A default; slot0 real oracle; weight max `*1.1` (132/204.6)). P5c2b day/night stat modifiers done 2026-11-26 (D-114: conditional effect bits `0x2`/`0x4` evaluated against `day_night_factor`; 31 items affected, slot0 unchanged; mode flags closed at defaults, bonus fields deferred to level-up/buff subsystem; full ctest 21/21). P5 effect runtime core done 2026-11-26 (D-115: aging/stat/save канал; producers potions/magic pending). P5e potions/food use done 2026-11-27 (D-116: right-click use, direct stats/timed effects/heal, BT_HERO stat block). P5f weapon sets A/B done 2026-11-27 (D-117: Z/inactive-slot toggle, stats/outfit/sheet/inventory). |
| P6 | Мир | глобальная карта, локации, квесты, дневник, торговля | P5 | `[~]` P6a1..P6a13 quest/event/trigger/door/location/party-role runtime done (2026-11-21, D-094/D-107/D-108: QuestRuntime + RS_QuestComplete/StageEnable/QuestEnable/StageComplete/StorylineQuestEnable 0x7000000..4 string names + 0x5..7 time-event handles (36/65); trigger 0x9, door 0x7000014 and location access 0x7000008 done; save/UI pending). P6a8 dialog/injury natives done 2026-11-23 (D-111: GetDialogEnabled/SetInjured supported, 38/65). |
| P7 | UI | все экраны и тач-раскладка | P5 | `[~]` P7a read-only quest journal implemented 2026-11-22, manual gate open (D-110). P7b read-only character sheet implemented 2026-11-23 (D-112: `CharacterOverlay`/`CharacterSheet`, five sub-tabs, 8 attributes, 27 skills in original order, 15 characteristics rows, equipped hero doll, opened by inventory skills tab and `C`). P7b2 original two-tab layout implemented 2026-11-24 (`CharacterTab{characteristics,skills}`, page content per manual gate, baked doll + read-only inventory icons; doll/font research closed — `docs/research/p7b2-character-sheet-doll-fonts.md`; `puppet_name` wear overlays stay P5b2-1; full ctest 21/21; commit cb6bee2). P7b3 text layout parity done 2026-11-25 (values centered in the original `FUN_120661cc` boxes via `draw_text_rect`; top strip colour/size/bold + crisp glyph rendering fixed; automated green, full ctest 21/21; manual gate PASSED by user 2026-11-25). Phase 1b2b4a: read-only `TradeOverlay` (NPC/Hero rows, two money, filters, scroll, exit); Phase 1b2b4b: интерактивный trade (buy/sell staging-ряды, net total, Exchange, ошибки); остальные экраны/тач — впереди |
| P8 | Аудио | замена `Dare.dll` (SDL_mixer/OpenAL) | P1 | `[~]` P8a (audio core + SFX) реализован 2026-12-08 (D-119): SDL-free `audio` слой (`SoundBank`/`Mixer`), `AudioDevice` на SDL2, WAV/OGG декодеры (`stb_vorbis`), проводка `D_PlaySound` → диалоговая озвучка `sounds/dialogs/`, CLI `--no-audio`/`--play-sound`/`--master-volume`; полный `ctest` 22/22, автоматически зелёный, manual audible gate open. P8b (музыка + день/ночной эмбиент `BLK_SENV`) реализован 2026-12-09 (D-120): `LvlEnvironment`, резолвер `.wav`→`.ogg`, потоковые WAV/OGG, `Soundscape` (loop/fade/day-night), проводка в `glgame` с `gv_sound_*`; focused-тесты зелёные, manual audible gate open. P8c (позиционный/3D-эмбиент `BLK_SENV.sounds`) реализован 2026-12-09 (D-121): `camera_world_center` (слушатель = камера), пространственные потоковые голоса в `Mixer`, SDL-free `Ambience` (радиус/день-ночь/панорама), проводка в `glgame`; focused-тесты зелёные, full ctest 23/23, manual audible gate open. P8c-followup (планировщик a,b + vol_b + effect volume) реализован 2026-12-10 (D-122): loop (`c&0x80`) непрерывен, one-shot перепланируется после клипа, интервал `a*100` мс + `round((b-a)*100*rand01)` при `c&0x8 && a<b`, громкость `vol_b` (`+0x20`) × `gv_sound_effect_vol/100`, `Mixer::is_active`, проводка `now_ms`/effect volume в `glgame`; full ctest 23/23 (1724.62 s), manual audible gate open. P8d (DS3D distance/pan) реализован 2026-12-10 (D-123): `Mixer` 3D listener (+z), inverse-distance gain `min/d` (rolloff 1, гейт `d<=max`), MS `CMultiPan3dObject` tangent-law stereo pan с near-field двумя проходами; `Ambience`/`glgame` передают source z и `listener_z=1.5`; full ctest 23/23 (2077.67 s), manual audible gate open. Остальные DARE/DS3D срезы (EAX/reverb, occlusion, surround) — по необходимости. **P8 audit (2026-12-10, D-124):** проведён аудит P8-1…P8-15 (статика/данные/live/port), отчёт `docs/research/parity-audit-p8-2026-12-10.md`; matrix — строки P8-1…P8-15 (12 `verified`, 2 `partial`, 1 `unverified` — manual gates open); открытые пробелы в `STATUS.md` → «P8 audit backlog» (P1 campaign parity: P8-B7 EAX закрыт как no-op 2026-12-11, D-126; прочее P2/P3 — distance formula, speak_vol). P8-B9 scheduler flags закрыт 2026-12-11 (D-127: `+0x34` — SENV-запись, `0x1` night/`0x2` day/`0x4` random-pos/`0x8` random-int/`0x40` 2D/`0x80` loop/`0x100` VAM; аудит ошибочно читал `0x8`=loop/`0x80`=3D; live `mech c=0x80`/`bulk c=0x08` и порт совпали, P8-8 → `verified`; код не менялся). P8-B12 camera mode 2 закрыт 2026-12-11 (D-125: mode 2 — доказанный default, generic `Mixer::Listener`/`top×front` basis, `--camera-mode`, full ctest 23/23 (2332.70 s), manual audible gate open). Manual audible gates P8a–P8d остаются `open` (пользователь). Android lifecycle — P9, не P8-пробел. P8-B7 EAX закрыт как no-op 2026-12-11 (D-126: 32-bit probe на `dsound.dll` SHA `6B6220AF…9671B5` даёт `QuerySupport` `E_NOTIMPL`/`support=0` для GUID1 `0xB/2/5/6` и GUID2 `4`; DARE без software-фолбэка, HRESULT `Set` игнорируется — оригинальный EAX беззвучен на этой системе, порт без reverb; manual gate остаётся). P8-B14 mech loop interval `a` — Outcome B 2026-12-11 (D-128: Client обнуляет `rec.a` при `c&0x80` в `0x120BE05D` (load-time), live mech `a=0`; порт использует raw `a` как `interval_min_ms` → задержка старта/grace ~2.5 с; P8-B14/P8-B16 закрыты 2026-12-11 (D-129: `Ambience::apply` обнуляет loop `interval_min/span` по `0x120BE05D`, mech loop без ~2.5 с задержки, bulk без изменений; full ctest 23/23 (2756.64 s); manual audible gate open. P8-B5 speaker geometry confirmed 2026-12-11 (D-130: DARE `Get`/`Set` forward to `IDirectSound8`; 32-bit probe `speaker_config=0x00000008`, enum 8 = STEREO\|WIDE → `[-90,+90]`; P8-B5 closed, P8-11 → verified; manual gate open). P8-B3 day/night ambience (2026-12-11, D-131): original policy verified static — continuous `f`/`1-f` (ramps 07/21), no `0.5` threshold, 1000 ms start/stop fades, day/night loops are DARE samples, Client-owned selection/host clock; port deviates (snap `day_night_factor>=0.5`, fade `gv_sound_fading` 300, streams, single voice) → Outcome B: B3 open, fix **P8-B17**; P8-7 original-side → verified, port P8-7 → partial; live factor/handles unverified. P8-B17 day/night crossfade done 2026-12-11 (D-132): `Soundscape` takes a `ClipProvider` and drives two sample-loop day/night clips with continuous `ambient_vol*f`/`ambient_vol*(1-f)`, 1000 ms endpoints, no `0.5` snap; `glgame` passes the raw factor and `SoundBank::get`; P8-B17 and P8-B3 closed, P8-7 port now equivalent (P8-13 8 equivalent/3 partial/1 gap); full `ctest` 23/23 (1933.02 s); manual gate open. P8-B2 SENV parser resolved 2026-12-11 (D-133): live `[0x46D864]`→`0x03E18BE8`→vtable `0x12131E70`→slot0 `Client.dll 0x120BDBC0`; `BLK_SENV` 48B→0x3C confirmed by disasm+live, `field6/field7/vol_b` match the port; B2 closed (no code change). P8 P3 residuals 2026-12-12: B4/B6/B8/B11/B15 closed; B10 partial (2/175 levels use groups, P8-B10b); D-134/D-135/D-136. P8-B10b closed 2026-12-12 (D-137): group `+0x38` scheduler modeled (unique ids, matured-window start, eligible random pick, `60000` ms cutoff, FPU truncate); `l12_1`/`l1_2` play one group member; group-0 separate-path deviation documented. |
| P9 | Android | APK, упаковка ассетов, тач-управление, жизненный цикл | P1–P8 | `[ ]` |
| P10 | Паритет и полировка | прохождение кампании, баланс, багфиксы | всё | `[ ]` |

**P0–P1 parity audit (2026-12-13, D-138; P0-7 closed D-139, P1-3 closed D-140, P0-19/P0-16 closed D-141, P1-12 closed D-143) — completed:** re-verification of all 32 `parity-matrix` rows (P0-1…P0-20 assets/formats, P1-1…P1-12 level/render) against the original binaries/data and the current port: **20 verified / 10 partial / 1 unverified / 0 contradicted / 1 superseded** (32; snapshots 16/12/1/2/1 → 17/12/1/1/1 → 18/12/1/0/1 → D-141 19/11/1/0/1 → D-143 20/10/1/0/1). P0 stays `[x]` (formats confirmed on the full corpus; open items are port robustness policy); P1 stays `[~]` (loader/render functional). Contradictions closed: **P0-7** CSX transparent-index (original first-match ascending, port previously `bgr&0xFF` highest-dup) closed 2026-12-13 by D-139; **P1-3** ADSC `number` → `anim_<number>`/`lao[number]` mapping (port previously sorted-index + `min(count,lao)`; broke `l3_2/l4_1/l4_2/l89_1_a`) closed 2026-12-13 by D-140 (tests `l1_1/l3_2/l4_1/l4_2/l89_1_a`); **P0-19/P0-16** animation edges (floor CSX frame slicing, `delay==0→1`) closed 2026-12-14 by D-141 (tests `test_csx_frames.cpp`/`test_animation.cpp`; full `ctest` 23/23, 1687.64 s). Evidence — `docs/research/parity-audit-p0-p1-2026-12-13.md`.

**P1-12 (alt masks/triggers) research — completed 2026-12-14 (D-142):** Outcome A
(verified): alt-маски используются в штатном игровом рендере через runtime-бит
subcell `0x40000000` (дверь закрыта → alt-массив `[+0x114]`, открыта → primary
`[+0x110]`; `FUN_1202f17c`/`FUN_1202b4b0`); alt-CSX грузится при `BLK_MDSC flags&1`
(stride `0xC8`); данные 175/175 LVL, 5036 masks, 110 `flags&1`, 34 sentinel,
157 alt-файлов, 110/110 flagged имеют alt. `trigger_*.csx` грузятся только
`GoldenLand.exe` (`0x425fac`), Client пути/читателя нет → P4/editor residual, не P1.
**P1-12a alt-mask render implemented 2026-12-14 (D-143):** closed→alt/open→
primary, tile→chunk `/2` (`lvl.cpp`/`level_loader.cpp`/`door_runtime.cpp`/
`mask_selection.cpp`/`level_screen.cpp`; tests `gl_assets` 295/295, `gl_game`
571/571, real `l6_2_2`, `glview_screenshot` 11/11; full `ctest` 23/23,
2382.06 s). P1-12 → `verified`. Residual: save-restored door state (P2),
trigger sprites (P4), manual visual gate OPEN (user). Evidence —
`docs/research/p1-12-alt-masks-triggers.md`.

**P1-12c (door visual open/close) research — completed 2026-12-15 (D-145,
Outcome A):** механизм извлечён (`docs/research/doors-visual-open-close.md`):
закрытая дверь = LVL static (`static_*`, `flags` бит 1; `Client.dll 0x1202d53c`
рисует только `(flags&1)&&(flags&2)`), open снимает бит 1 (`0x12038d38`) →
виден открытый проём `layer.jpg`; alt-маски переключаются по группе `alt_*`
(5-я строка `BLK_DOOR`, `FUN_1202b4b0`), а не `cg_*`; hover-подсветка —
белый силуэт `trigger_<N>.csx` (`0x1202e1fc` + `0x12039244`) — residual
P4/EF_DOOR. Найдено: P1-12a использует `cg_*` клетки для alt (ошибка),
P1-2 игнорирует видимость статиков и сортирует их по `number` — оба
`partial`; P1-12 → `partial`; live P0–P1 tally (32) **18 verified / 12
partial / 1 unverified / 0 contradicted / 1 superseded**. Следующий шаг —
**P1-12d** (static visibility + alt-group cells + file order; tests +
user visual gate `l6_2_2`). Production-код в P1-12c не менялся.

**P1-12d door visual fix implemented 2026-12-15 (D-146):** `LvlDoor` хранит
6 строк; `LevelStatic.name/flags`, `LevelDoor.alt_cells/static_name/inverted/
visual_open`; loader в файловом порядке + начальное состояние SEF-дверей;
`apply_door_static` переключает `flags` бит 1; `rebuild_door_masks` по
`alt_*` клеткам; `LevelScreen` рисует только видимые статики и переключает
их в `set_door_state`. Tests: `gl_game_tests` 573/573, `gl_assets_real_tests`
`*level loader*` 10/10, `glview_screenshot_tests` 11/11, full `ctest` 23/23
(1921.57 s). P1-2/P1-12/A8-5 → `verified`, P1-12c closed, P1-12d verified;
live P0–P1 tally **20 verified / 10 partial / 1 unverified / 0 contradicted /
1 superseded**. Residual: hover trigger silhouette (P4/EF_DOOR), `.ssh`
sound (P8), server→client sync unverified. Manual visual gate `l6_2_2`
**PASSED** (user, 2026-12-15).

**P1-12e cell-mask selection parity fix 2026-12-15 (D-147):** user bug —
`l6_2_2` персонаж у косяка `door_cand_room` (mask 72) скрыт частично, должен
быть виден поверх. Root cause: в `select_cell_mask` отсутствовало условие
оригинала `x >= renderer+0x9588` (`0x1202bc54`, person big cell x), и
`draw_rect_masks` использовал общий набор id по строке кадра вместо
per-column/subcell выбора `renderer+0x839c[sub*0x3c+col*4]` (`0x1202f17c`).
Fix: condition в `select_cell_mask(..., person_cell_x)`;
`select_column_masks` (вместо `select_row_mask_ids`);
`draw_rect_masks(person_x, person_y, ...)` рисует subcell только при
`applies[sub] && cell.mask == selection.mask_index[sub]`; вызовы передают
`movement.x`/`hero.x`. Tests: `test_mask_selection` right-boundary/per-column,
real `l6_2_2` row52 col80/82, `test_hero_wear_real`; focused 9/9,
`glview_screenshot_tests` 11/11, full `ctest` 23/23 (2644.22 s). Manual
visual gate `l6_2_2` **PASSED** (user, 2026-12-15).

**Next task (next session): trigger/interaction runtime + hover highlight/
cursor.** User 2026-12-15: в оригинале двери открываются по игровым условиям
(hero-активация LVL/SEF-триггеров, `BLK_DOOR` open/close triggers `T9..T23`,
переходы, сундуки/шкафы), при наведении на дверь/переход/сундук/шкаф —
подсветка и смена курсора. В порте этого нет (только NPC click→диалог,
`RS_SetDoorState`/`TriggerRuntime` state). Нужен research → spec → plan;
оригинал: `EF_TRIGGER`/`EF_DOOR`, `0x1202e1fc`+`0x12039244`, `trigger_*.csx`,
cursor/trigger runtime.

**P4d (hero equipment/render) — accepted:** HAD/IAD/SEQ-парсеры, engine-композитор (`FUN_0042279C`), `HeroVisual`, hero-рендер в `LevelScreen`/`glview`/`glgame`; golden slot0 idle совпал, shadow draw-origin по live. Экипировка из save — P5a. Детали — `docs/research/p4d-hero-wear.md`, `STATUS.md`.

**P5g (visual `LE_CastMagic`) — done 2026-11-30 (automated green, manual gate open):** 7 скриптовых вызовов `vis_light/gods/elementals/dark`; общий MDF-парсер (97/97), `MagicCatalog` с caller-supplied `Loader`, `MagicRuntime`, native `0x2000002` supported (39/65), back/front CSX-рендер в `LevelScreen`, `glgame --cast-magic`; full `ctest` 21/21 (1852.84 s). Research — `docs/research/p5g-visual-cast-magic.md`, spec — `docs/specs/2026-11-27-p5g-visual-cast-magic-design.md`, plan — `docs/plans/2026-11-27-p5g-visual-cast-magic.md`, **D-118**.

**Phase 1b2b2f (per-person pre-loot RNG) — done 2026-11-11:** общий NPC RNG-поток теперь включает weapon + spawn init в SEF-порядке после loot каждой персоны (`game::consume_person_init_rng`): `FUN_1401d99c` (`coin(0.5)` по `weapon`-блоку) и `FUN_14021bc8` (`range(3000,10000)`); live `l1_1` oracle 0/N (items 22/22, mods 14/14), D-064.

**A8 parity (cell masks) — implemented:** engine-модель `ApplyCellMask`; `Level::MaskCellGrid` из LVL (`flags=relief|sound<<16`, `mask=LvlTile.mask`), `select_cell_mask` (сканы вправо/вниз), `LevelScreen` выбирает mask id в строке персонажа и рисует клетки кадра с этим id; baseline удалён. `ctest` 17/17; manual gate PASSED 2026-11-04. Детали — `docs/specs/2026-11-03-a8-mask-parity-design.md`, research `a8-mask-parity.md`.

**Parity matrix & decomp reference (Phase 0) — done 2026-11-05:**
`docs/research/parity-matrix.md` — 174 строки покрытия (на 2026-11-11:
`verified` 51, `partial` 73, `unverified` 22, `missing` 16,
`contradicted` 2, `superseded` 10); `docs/research/decomp-index.md` + локальный корпус
`Server.dll` (1108 функций, SHA-256
`418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837`) в
`.local/decomp/server/`; D-048. Phase 1a (VM parity + native dispatch)
закрыта 2026-11-06; Phase 1b1 (person parameters) закрыта 2026-11-06,
Phase 1b2a (Hero inventory queries) закрыта 2026-11-06, Phase 1b2b1 (Hero
inventory mutations) закрыта 2026-11-06 (supported 13/65, 49 unsupported +
3 vm_internal); Phase 1b2b2a (NPC `.inv` loot research) закрыта 2026-11-07:
алгоритм восстановлен, полный паритет `blocked` по specials
(`FUN_14047284`/`DAT_14088df4`, shared RNG), `BT_RGINF`, источнику
`+0x26c4`, stacking и live-оракулу (research 1b2b2c 2026-11-10:
implementable scoped, D-059); RNG-паритет D-053 реализован
(2026-11-08, D-054). Phase 1b2b2b (core NPC `.inv` loot) закрыта
2026-11-08: `parse_inv`, `NpcLootGenerator` (`FUN_1404b1c0`), NPC main
containers при загрузке уровня, real `l1_1` oracle, D-055; restock
blocked. Phase 1b2b3 (inventory transfers) закрыта
2026-11-08: `transfer_item`/`transfer_all` (Hero/NPC main), трансферные
нативы `0x5000001`/`0x5000003` (supported 15/65, 47 unsupported + 3
vm_internal), real `l1_1.p387_poison_plotnik` dialog, D-056. Phase 1b2b4a
(read-only trade overlay) закрыта 2026-11-09: `RS_PassToTradePanel`
(`0x700000D`) supported (16/65, 49 unsupported + 3 vm_internal), pass-1
`entity+0xC` как NPC trade list, `TradeOverlay`, D-057. Phase 1b2b4b
(trade transactions) закрыта 2026-11-09: `TradePrice` (PC=53/double —
superseded by D-062: binary32/PC=24),
whole-stack `buy_trade`/`sell_trade`/`exchange_trade` (net money,
atomic errors), staging/Exchange UI, `glgame` hooks, D-058, full
`ctest` 19/19; trade-нативы `0x5000006`/`0x5000007`, restock
и save — вне scope. Phase 1b2b2c (specials research) done 2026-11-10:
**implementable scoped** (DB `specials.scr`, manager
`DAT_14088df4 = *(host+0x84) = DAT_00469d54`, R4–R10, price multipliers
structurally resolved; analytic `l1_1` 18/9/12, 1057→1329 draw, final
`0x48CAA370`). **Phase 1b2b2d (specials implementation) done 2026-11-10:**
parser `specials.scr`, `SpecialEngine` R4–R10, production `glgame` wiring
(DB + `mod_count` from ITM effects; `--no-specials` mode), analytic regression oracle
`l1_1` 174/287/0, full `ctest` 19/19, D-060. Historical note: live NPC-mod oracle and live
FPU-CW were mandatory acceptance gates; NPC-mod oracle закрыт 1b2b2f/D-064 (`items 22/22, mods 14/14`); live price CW Stage 4 закрыт 2026-11-12/D-065 (`price=0x007F`, FPU-гейт PASS).
Status: `done` (live gates closed). P2-15b save-load first increment done
(2026-11-12, D-066); P2-15b1a save entities parser done (2026-11-14, D-070:
2599/2599 tail sections exact, type histogram, PNAME invariant, 36-byte
RGINF); P2-15b1b1 restore person fields done (2026-11-14, D-072: type-2
decoder, BT_TRIBE names, occurrence-matched BT_ENTS restore, optional
saved HP/EP, glgame hook; real 19 pinned 0/N, 28-save aggregate
496/43/3; P2-15b1b2 containers done (2026-11-15, D-073: c0/c1 restored, c2 decoded, O4 19/19 + 115,405/115,405 defs, duplicates last-wins); P2-15b1b3 RGINF gate done (2026-11-16, D-074: decision + force gate + BT_ENTS order; due {20,23}; slot0 pins unchanged); P2-9 35 Hz research done and P2-9a/b implemented
(2026-11-13, D-068; 28 ms gate, one tick per host frame, one simulation
step per tick, headless 16 ms frame schedule; residuals U1/pause/config).
Дальше — P5+/P6/P7.

## Архитектура (кратко)

```
app/        состояния приложения, точка входа
platform/   окно, ввод (клавиатура/мышь/тач/геймпад), время, ФС, логирование (SDL2/Android)
core/       цикл, конфиг .ini, консоль/команды, события
assets/     VFS, форматы и декодеры (без SDL и платформенных API)
render/     текстуры, спрайты, изометрия, камера, анимации, UI-примитивы
script/     CS VM + AgeScript + биндинги нативных функций
game/       мир, персонажи, предметы, локации, системы
ui/         экраны, диалоги, HUD, тач-раскладка
audio/      музыка/звук
ServerCore / ClientCore — граница оригинальной клиент-серверной архитектуры
```

Соответствие оригиналу:

- `SERVER.DLL` → `game/` + `script/` (логика, симуляция, скрипты).
- `CLIENT.DLL` → `render/` + `ui/` + `audio/` (представление).
- `GoldenLand.exe` → `app/` + `platform/` + `core/` (хост, окно, консоль, цикл).

## Документы

- `AGENTS.md` — правила работы и сохранения контекста.
- `docs/STATUS.md` — текущее состояние и следующая задача.
- `docs/DECISIONS.md` — журнал решений (ADR).
- `docs/specs/` — утверждённые спецификации подпроектов.
- `docs/plans/` — планы реализации.
- `docs/research/` — факты о бинарниках, форматах, поведении (с источниками).
