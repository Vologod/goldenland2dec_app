# P1-12c — door visual open/close research design

Дата: 2026-12-15. Статус: approved (дизайн согласован пользователем, 2026-12-15).

Research-гейт по пользовательскому багу: на `l6_2_2` открытая дверь
визуально остаётся закрытой. Диагностика — `docs/research/doors-visual-open-close.md`.
Прежде чем менять код — выяснить, как оригинал меняет видимый арт двери
при open/close.

## 1. Цель

Статически (и, при необходимости, read-only live) определить:
- что делает двухсостоянийный класс двери `Client.dll` (`0x12039410` ctor,
  `0x12039190` update, `0x12038d38`) кроме alt-маски и `.ssh`-звука;
- рисует ли Client `EF_DOOR` (тип `0x20`) и какой у него арт/состояние;
- скрывается/подменяется ли `static_*`/анимация/фон при open/close;
- есть ли скрипт/натив (кроме `RS_SetDoorState`), меняющий визуал;
- какие ассеты в данных являются кандидатами на closed/open арт;
- outcome A/B/C и точный scope будущей реализации.

Production-код в этом срезе не меняется.

## 2. Scope

Входит:

- Двухсостоянийный класс двери: поля, vtable, ctor/update, вызовы рендера
  (`FUN_12038d38`, `FUN_1202b4b0`, `FUN_12039190`), строки/ассеты, которые
  он грузит или адресует.
- `EF_DOOR` (тип `0x20`): Server factory/reader/поля (`FUN_1405c83c`,
  `FUN_140242f4`, `RS_SetDoorState`/`FUN_14024228`), Client dispatch
  (`0x1202e148`/`0x1202e094`), baseline (`FUN_1202bab0`, `+0x3c4`), наличие
  sprite/asset и путь обновления состояния server → client.
- Статики/анимации/LVL: `BLK_SDSC static_*`, `BLK_DOOR`, SEF `doors`
  (`is_opened`, `script_name`, `cells_name`, `literary_name_*`), загрузчик
  и рендерер статиков (`FUN_1202d53c`), возможная связь static ↔ door
  state/cell group.
- Скрипты/нативы: что ещё кроме `SetDoorState` может менять визуал двери.
- Данные: `l6_2_2` и корпус 175 LVL/SEF — кандидаты CSX/anim для
  closed/open арта, соответствие door → static/entity/cells (0/N counts).
- Сравнение с текущим портом (`LevelScreen`, `DoorRuntime`, рендер статиков).

Не входит:

- Реализация open/close визуала в порте (отдельная задача по outcome A).
- Полный P4 `EF_DOOR` render, кроме того, что нужно для доказательства
  механизма визуала двери.
- Изменение A8/D-037 normal/alt масок (P1-12a/b).

## 3. Метод

- Static: `llvm-objdump -d` (`Client.dll`/`Server.dll`/`GoldenLand.exe`),
  `llvm-strings`, PE section→VA mapping; декомпилятор только с проверкой
  дизассемблером.
- Data: inventory ассетов/записей по 175 LVL/SEF и пакам (временные
  harnesses вне repo, `%TEMP%`), counts 0/N.
- Live (опционально): read-only инспекция запущенной игры/консоли или
  скриншот-сравнение, только если статика не даёт однозначного ответа и
  пользователь готов запустить игру; агент manual pass не подтверждает.
- Comparison: текущий порт.

## 4. Outcomes

- **A. Механизм извлечён (entity/static/anim/script):** зафиксировать
  точное правило/поля/ассеты, завести отдельную задачу на реализацию
  open/close визуала (acceptance + визуальный гейт пользователя).
- **B. Client не меняет отдельный арт (только `layer.jpg`/статика/
  маски):** закрыть как паритетное отсутствие пробела или явно
  задокументировать ограничение; порт не меняется.
- **C. Не пиннится:** записать проверенные факты + open questions; при
  необходимости — live-гейт пользователя.

## 5. Deliverables

- `docs/research/doors-visual-open-close.md` (evidence: файл, SHA-256,
  VA/RVA, инструмент, наблюдение; outcome).
- `docs/research/parity-matrix.md` (строка P1-12c / P1-12 статус по outcome).
- `docs/STATUS.md`, `docs/PROJECT.md` при необходимости.
- `docs/DECISIONS.md` **D-145** (outcome-политика).
- Spec/plan.

## 6. Критерии приёмки

- Каждый вопрос (door class, EF_DOOR, static/anim/фон, scripts/natives,
  data candidates) имеет ответ + evidence (RVA/инструкции/data/live) или
  `unverified` с описанием поиска.
- Data counts по `l6_2_2`/корпусу записаны (0/N).
- Outcome A/B/C; при A — отдельная задача с acceptance; при B/C —
  обоснование и что дальше.
- Matrix/STATUS/PROJECT/D-145 обновлены; production-код не изменён;
  docs UTF-8 без BOM.

## 7. Риски

- `layer.jpg` содержит закрытую дверь как часть фона — открытый арт может
  быть отдельным спрайтом/анимацией; не принять маску за арт.
- Декомпилятор ненадёжен для регистровых аргументов/склейки — дизасм
  обязателен.
- Двухсостоянийный класс может оказаться не только дверью (RTTI-имя не
  извлечено в P1-12 research) — подтверждать связь с дверями.
- Live-наблюдение может быть недоступно; статический evidence остаётся
  основным.
