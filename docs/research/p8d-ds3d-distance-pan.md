# P8d — DS3D distance attenuation + stereo pan (research)

Дата: 2026-12-10. Статус: research-гейт для Tasks 2–3 / D-123.
Источник истины — оригинальные бинарники (`dsound.dll`, `dare.dll`/`Client.dll`),
сверка с эталоном Wine `dlls/dsound/sound3d.c` (`DSOUND_Calc3DBuffer`).

Итог: формула затухания и константы извлечены из `dsound.dll` и **полностью
совпадают** с Wine (`gain = min / (min + rolloff·(d−min))`, −6 дБ на удвоение
при `rolloff=1`). Панорама в Microsoft `dsound.dll` реализована в
`CMultiPan3dObject` (двух-спикерная интерполяция через `tan` + near-field
blend); при типичных для игры `minDist≥3.4` и `d≥min` near-field-ветка
неактивна. Эталон для порта — equal-power между соседними спикерами (Wine,
stereo `−90°/+90°`), см. §8–§9.

---

## 1. Бинарники и метаданные

| файл | SHA-256 | версия | ImageBase |
|---|---|---|---|
| `C:\Windows\SysWOW64\dsound.dll` | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `10.0.22000.2176 (WinBuild.160101.0800)` | `0x51080000` |
| `I:\Games\Златогорье-2\dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | — | `0x10000000` |

Инструменты: Ghidra 12.1.4 headless (импорт + декомпиляция), `llvm-objdump`
(дизассемблер для проверки x87/регистровых аргументов), `Get-FileHash`.
Все VA ниже: `RVA = VA − 0x51080000`.

Как оригинал доходит до DS3D (из `docs/research/p8c-positional-audio.md`,
`docs/specs/2026-12-10-p8d-ds3d-distance-pan-design.md` §3):

- `DARE_ChannelSet3DAttributes` (RVA `0x8d70`) вызывает методы
  `IDirectSound3DBuffer` (min/max distance, cone angles, cone outside volume).
- `DARE_Apply3D` (RVA `0x5c20`) вызывает `CommitDeferredSettings` листенера.
- `DARE_Set3DFactors` (RVA `0x5d70`) пропускает аргумент `<0`; клиент шлёт
  `Set3DFactors(-1,1,1)` → rolloff `1`, doppler `1`; distance-фактор не влияет
  на затухание в модели Microsoft/Wine (в Wine он масштабирует только doppler).
- ⇒ затухание/панорама считаются внутри DirectSound3D. Ниже — что именно.

---

## 2. Классы и vtable-ы (Ghidra)

Строки классов найдены `FindStrings.java`, xref — `Xrefs.java`:

| строка | VA | RVA | xref |
|---|---|---|---|
| `Constructing CSw3dObject` | `0x5108716c` | `0x716c` | `FUN_510a5fa7+0x36` |
| `Constructing CMultiPan3dObject` | `0x510872dc` | `0x72dc` | `FUN_510a5fa7+0x64` |

`FUN_510a5fa7` (RVA `0x25fa7`) — комбинированный конструктор:

```
FUN_510a37da(...)                 ; C3dObject
*this = &PTR_FUN_510810c8         ; CSw3dObject vtable   (VA 0x510810c8, RVA 0x10c8)
*this = &PTR_FUN_51081284         ; CMultiPan3dObject vtable (VA 0x51081284, RVA 0x1284)
```

Иерархия: `C3dObject` (vtable `PTR_FUN_5108115c`, RVA `0x115c`) →
`CSw3dObject` (RVA `0x10c8`) → `CMultiPan3dObject` (RVA `0x1284`).
`DumpVtable.java` подтвердил перекрытия: `CMultiPan` заменяет слоты
0 (`0x510a6080` dtor), 24 (`0x510a6710`), 26 (`0x510a6770`), 35 (`0x510a6930`),
36 (`0x510a6420`), 37 (`0x510a6d70`), 39 (`0x510a6ea0`), 40 (`0x510a77c0`) и др.

Базовый `C3dObject` (`FUN_510a37da`, RVA `0x237da`) хранит параметры
DS3DBUFFER двумя копиями: «активные» `0x08..0x16` (байты `0x20..0x58`) и
«отложенные» `0x18..0x26`; `Commit` (`FUN_510a4000`, RVA `0x24000`;
`FUN_510a42a0`, RVA `0x242a0`) копирует по битовой маске dirty `0x27`.
Карта активных полей (dword-индексы, из `FUN_510a4000`):

| поле | байт | смысл | дефолт в ctor |
|---|---|---|---|
| `[0x08..0x0a]` | `0x20` | velocity | `0,0,0` |
| `[0x0b..0x0d]` | `0x2c` | position | `0,0,0` |
| `[0x0e],[0x0f]` | `0x38`,`0x3c` | cone inside/outside angle | `0x168`=`360` |
| `[0x10..0x12]` | `0x40` | cone orientation | `(0,0,1)` (`0xf54/0xf58/0xf5c`) |
| `[0x13]` | `0x4c` | cone outside volume | `0` |
| `[0x14]` | `0x50` | **min distance** | `0x3f800000`=`1.0f` |
| `[0x15]` | `0x54` | **max distance** | `0x51091078`=`1.0e9f` |
| `[0x16]` | `0x58` | mode (`0`=NORMAL,`2`=HEADRELATIVE) | `0` |

`CMultiPan3dObject` (`FUN_510a5fa7`) дополнительно хранит: `+0xbc` —
3D-расстояние; `+0xd4` — флаг «вышли за max»; `+0xe8` — distance gain;
`+0xe0` — cone gain; `+0xec`=`+0x14` — указатель на листенер/устройство;
`+0xf4` — аддитивный offset громкости; `+0xf8` — float-фактор; `+0xfc/+0x100/+0x104`
— позиция источника; `+0x108…` — массив линейных gain по спикерам.

---

## 3. Distance attenuation (вычисление gain)

`FUN_510a5ec0` (RVA `0x25ec0`) — пересчёт дистанционного gain в `this+0xe8`:

```
fVar1 = *(float *)(this + 0xbc);                      // d (см. §4)
fVar2 = *(float *)(this + 0x54);                      // maxDistance
bVar3 = (fVar2 < fVar1);                              // d > max
if (bVar3) { *(0xbc) = fVar2; fVar1 = fVar2; }        // clamp d = max
*(uint *)(this + 0xd4) = bVar3;                       // out-of-range flag

if (*(int *)(this + 0x14) == 0) local_10 = 1.0f;      // нет листенера → rolloff 1
else  local_10 = *(float *)(*(int *)(this + 0x14) + 0x5c);  // rolloff factor
fVar2 = *(float *)(this + 0x50);                      // minDistance

if (fVar1 <= fVar2 || local_10 <= 0.0f)
    gain = 1.0f;
else
    gain = fVar2 / ((fVar1 - fVar2) * local_10 + fVar2);   // min / (min + rolloff*(d-min))

*(float *)(this + 0xe8) = gain;
```

То есть при `d ≤ min` → `1`; при `d > max` расстояние зажимается к `max` и
ставится флаг `0xd4`; иначе

```
gain(d) = minDistance / (minDistance + rolloffFactor · (d − minDistance))
```

При `rolloff = 1` это `min/d` — **inverse-distance**, ровно −6.02 дБ на
удвоение расстояния. Константы `rolloff` (листенер `+0x5c`), `min`/`max`
(буфер `+0x50`/`+0x54`) — из `report` выше; в игре `rolloff=1`
(`Set3DFactors(-1,1,1)`), `min`=field6 (`≈3.4..4.1` клетки), `max`=field7
(`≈50..64` клетки).

### 3.1 Гейт `d > max`

`FUN_510a635e` (RVA `0x2635e`) превращает флаг `0xd4` (или
`cone·dist ≤ 0`) в `−10000` (соответствует −100 дБ, т.е. тишина). Значит у
Microsoft `d>max` **мьютит** (не просто клампит), независимо от
`DSBCAPS_MUTE3DATMAXDISTANCE`. Это согласуется с клиентским гейтом
`d² > outer² → 0`.

### 3.2 Перенос gain в громкость (внутренняя шкала)

`FUN_510a635e`: если флаг/`0`, вернуть `−10000`; иначе
`ftol(602.059991328 · log2(0xe8 · 0xe0)) − 500` (сотые доли дБ амплитуды).
`0x51091050` = `602.05999` = `2000·log10(2)`. Относительное затухание
между точками = `20·log10(gain)` дБ; константа `−500` — фиксированный
внутренний сдвиг микшера и на форму кривой не влияет.

---

## 4. 3D-расстояние

`FUN_510a6930` (RVA `0x26930`, SetPosition) копирует 3 float из аргумента в
`this+0xfc/+0x100/+0x104` и, если вектор не нулевой, кладёт в `this+0xbc`
`FUN_510a176f(arg)`.

`FUN_510a176f` (RVA `0x2176f`), подтверждено `llvm-objdump`:

```
fld [ecx]; fld [ecx+8]; fld [ecx+4]
; f = x*x; ... ; f = x*x + z*z; f = f + y*y
call sqrtf
return sqrt(x*x + y*y + z*z)
```

⇒ `d = |pos| = sqrt(x²+y²+z²)`. В режиме NORMAL позиция — это уже
`source − listener` (разность считает слой выше), в HEADRELATIVE — сам
вектор позиции; в обоих случаях `d` — евклидова длина 3D-вектора,
включая `z` (listener `z=1.5`, источник `z=0`).

---

## 5. Панорама — Microsoft `CMultiPan3dObject`

`FUN_510a610e` (RVA `0x2610e`) — расчёт линейных gain по спикерам в
массив `this+0x108`, затем конвертация в сотые дБ (`301.03·log2(gain)`,
`0 → −10000`; `0x51091048`=`301.02999`=`1000·log10(2)`).

Структура (константы — из `DumpFloats.java`, double по указанному адресу):

```
x = pos[0] (=this+0xfc);  z = pos[2] (=this+0x104)
angle = atan2(x, z)                          // азимут в радианах
if (|x| < 1e-5 && |z| < 1e-5)                // 0x51090fb8 = 1e-5
    gain[all speakers] = 1/nSpeakers         // идеальный центр
else {
    if (|x| >= 2.5 || |z| >= 2.5)            // 0x51091038(float)/0x51091010(double)=2.5
        w = 1.0
    else {
        r = sqrt(x*x + z*z)
        if (r >= 2.5) w = 1.0
        else { w = r/5.0 + 0.5;              // 0x51091028=5.0, 0x51090fe8=0.5
               FUN_510a656d(..., w,      angle);
               angle += π;                    // 0x51091018 = π
               w = 1.0 - w; }
    }
    FUN_510a656d(..., w, angle);             // второй «ближайший» спикер
}
```

`FUN_510a656d` (RVA `0x2656d`) — интерполяция между двумя ближайшими
спикерами: берёт массив углов спикеров `double*` из
`(*(this+0xec)) + 0xb0` (число спикеров — `+0xac`), находит два ближайших
к азимуту (`≠`, порог `1e-5`, `0x51091088=−π`, `0x51091030=2π`,
`0x51091020=4.0` как стартовый минимум), и распределяет вес:

```
if (|Δ1| ≥ 1e-5 && |Δ2| ≥ 1e-5) {
    t  = tan(Δ)                                // 0x51090ff8 = 1.0
    g1 = w / (1.0 + t);
    gain[spk1] += g1;
    gain[spk2] += g1 * t (+ накопленное);
} else if (одна Δ ~ 0)
    gain[spk2] += w;
else
    gain[spk1] += w;
```

Ключевые наблюдения:

- Панорама зависит от **геометрии спикеров** листенера (`SetSpeakerConfig`),
  а не от фиксированной stereo-пары; число и углы — из `owner+0xac/0xb0`.
- Near-field blend (`w = r/5 + 0.5` при `r < 2.5`) активен только вблизи;
  при `d ≥ 2.5` `w = 1.0` и панорама — «жёстко» на ближайший спикер/пару.
- Для игровых источников `minDist ∈ [3.4, 4.1] > 2.5` и `d ≥ min`, поэтому
  near-field-ветка **не срабатывает**; затухание определяется §3.
- Плоскость азимута у Microsoft — слоты `[+0xfc]`/`[+0x104]` (x,z в
  трансформированном listener-relative пространстве), не сырые мировые
  x,y; поэтому нельзя напрямую сопоставлять с мировым east/west без
  учёта поворота листенера.

---

## 6. Панорама — эталон Wine `DSOUND_Calc3DBuffer`

Ключевые строки `dlls/dsound/sound3d.c` (master, прочитан целиком):

```
if (flDistance > flMaxDistance) { MUTE3DATMAXDISTANCE ? mute : flDistance = flMaxDistance; }
if (flDistance < flMinDistance) flDistance = flMinDistance;
flDistance = flMinDistance + (flDistance - flMinDistance) * flRolloffFactor;
lVolume -= log10(flDistance/flMinDistance * flDistance/flMinDistance) * 1000;
...
ingain = pow(2.0, lVolume / 600.0) * 0xffff;   // амплитуда ∝ min/flDistance
...
vLeft = cross(vOrientFront, vOrientTop);
flAngle   = AngleBetweenVectorsRad(&vLeft, &vDistance);
flAngle2  = AngleBetweenVectorsRad(&vOrientFront, &vDistance);
if (flAngle2 > M_PI_2) flAngle = -flAngle;
flAngle -= M_PI_2;
if (flAngle < -M_PI) flAngle += 2*M_PI;        // signed azimuth, 0=front, +right
...
a = (flAngle - speaker_angles[i]) / (speaker_angles[i+1] - speaker_angles[i]);
gain[i]   = sqrtf(1.0f - a) * ingain;
gain[i+1] = sqrtf(a)       * ingain;            // equal-power между соседями
```

Сопоставление:

- **Distance:** идентично §3. `pow(2, lVolume/600)` сводится к
  `ingain ∝ min/flDistance = min/(min+rolloff·(d−min))`, т.е. та же формула
  Microsoft. `d<min → 1`, `d>max` — Wine клампит (или мьютит при флаге),
  Microsoft всегда мьютит.
- **Pan:** Wine — equal-power `sqrt(1−a)/sqrt(a)` между соседними спикерами,
  stereo-пара `−90°/+90°` (`DSSPEAKER_STEREO`/headphone). Microsoft
  `CMultiPan` — тот же принцип (два ближайших спикера), но интерполяция
  через `tan` и с near-field blend. Для кардинальных направлений оба
  дают одинаковые крайние значения; между ними кривые немного различаются.

---

## 7. Числовая таблица (oracle)

Rolloff = 1; `min`=minDistance, `max`=maxDistance; `front=(0,−1,0)`,
`top=(0,0,1)`, stereo speakers `L=−90°`, `R=+90°`. Значения L/R уже
включают distance gain. Источник: distance — `FUN_510a5ec0` (совпадает с
Wine); L/R — equal-power `a=(angle+90°)/180°`, `L=√(1−a)`, `R=√a` (Wine).

| d / угол | gain | L | R | источник |
|---|---|---|---|---|
| d = min, front (0°) | 1.0 | 0.7071 | 0.7071 | dsound §3 + Wine §6 |
| d = 1.5·min, front | 0.6667 | 0.4714 | 0.4714 | dsound §3 (m/1.5m) |
| d = 2·min, front | 0.5 | 0.3536 | 0.3536 | dsound §3 + Wine §6 |
| d = max, front | min/max | min/max·0.7071 | min/max·0.7071 | dsound §3 (rolloff 1) |
| d > max | 0 | 0 | 0 | dsound §3.1 (mute) |
| d = min, east (+90°) | 1.0 | 0 | 1.0 | Wine §6 (right speaker) |
| d = min, west (−90°) | 1.0 | 1.0 | 0 | Wine §6 (left speaker) |
| d = min, north/south (0°/180°) | 1.0 | 0.7071 | 0.7071 | Wine §6 (front/back→center) |
| d = min, NE +45° | 1.0 | 0.5 | 0.8660 | Wine §6 (a=0.75) |
| d = min, SE −45° | 1.0 | 0.8660 | 0.5 | Wine §6 (a=0.25) |

Проверка equal-power: `L²+R² = 1` для всех строк с `gain=1`
(`0.7071²·2 = 1`, `0.5²+0.8660² = 1`). Для `d>min` L/R масштабируются на
`gain`; сумма мощностей `= gain²`.

Примечание: таблица — эталон Wine/stereo. Microsoft `CMultiPan` при
`d<2.5` добавил бы near-field blend (§5), но игровые источники имеют
`minDist≥3.4`, поэтому для них таблица применима без поправки.

---

## 8. Вывод для порта / D-123

- **Distance (verified, MS == Wine):**
  `d = √((sx−lx)²+(sy−ly)²+(sz−lz)²)`;
  `e = min + (clamp(d,min,max) − min)·rolloff`, `rolloff=1`;
  `gain = d ≤ min ? 1 : min/e`; `d > max → 0`.
  Относительное затухание `20·log10(gain)` дБ (−6.02 дБ на удвоение).
- **Pan (verified):** equal-power между соседними спикерами; для stereo
  `−90°/+90°`: `a=(angle+90°)/180°`, `L=√(1−a)·gain`, `R=√a·gain`;
  `front=(0,−1,0)`, `top=(0,0,1)`, `left=front×top=(−1,0,0)`.
- **Расхождение MS vs Wine:** только (а) `d>max` — MS всегда мьютит
  (`−10000`), Wine клампит, если не выставлен `MUTE3DATMAXDISTANCE`;
  (б) панорама `CMultiPan` — `tan`-интерполяция + near-field blend при
  `d<2.5`. Для игры при `minDist≥3.4` и `rolloff=1` различие панорамы на
  кардинальных углах отсутствует; near-field неактивен. Портить D-123 не
  требуется; при желании абсолютного паритета `d>max` — всегда 0 (уже так
  в дизайне).
- **Open:** точная геометрия спикеров Microsoft-листенера (`owner+0xac/0xb0`)
  на машине пользователя; для порта берётся stereo `−90°/+90°` (по дизайну).

---

## 9. Воспроизводимость

Скрипты Ghidra (temp, не коммитятся): `%TEMP%\dsound_rev\{FindStrings,
Xrefs,DecompileAt,DumpVtable,DumpFloats,DumpRange}.java`.

```powershell
$env:JAVA_HOME="I:\goldenland2dec\.local\toolchains\jdk-21.0.12.1+1"
$gh="I:\goldenland2dec\.local\toolchains\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat"
$proj="$env:TEMP\ghidra_dsound"; $sc="$env:TEMP\dsound_rev"
& $gh $proj dsound -import "C:\Windows\SysWOW64\dsound.dll" -overwrite
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript FindStrings.java "Constructing CSw3dObject"
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript Xrefs.java 5108716c
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$env:TEMP\dsound_rev\ctors.c" 510a5fa7
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpVtable.java 51081284
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$env:TEMP\dsound_rev\math.c" 510a5ec0 510a610e 510a656d 510a635e 510a6930 510a176f 510a5950
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpFloats.java 51091078 51091038 51091010 51091028 51090fe8 51091018 51091030 51091088 51091020 51091090 51090ff8 51090fb8 51091048 51091050
# x87 проверка: llvm-objdump --start-address=0x510a6300 --stop-address=0x510a6420
```

RVA-сводка (VA − `0x51080000`):

| RVA | символ | роль |
|---|---|---|
| `0x237da` | `FUN_510a37da` | `C3dObject` ctor (дефолты DS3DBUFFER) |
| `0x25fa7` | `FUN_510a5fa7` | `CMultiPan3dObject` ctor |
| `0x25ec0` | `FUN_510a5ec0` | **distance gain** |
| `0x2610e` | `FUN_510a610e` | **pan: распределение по спикерам** |
| `0x2656d` | `FUN_510a656d` | pan: тангенс-интерполяция 2 спикеров |
| `0x2635e` | `FUN_510a635e` | gain → сотые дБ (`602.06·log2 − 500`; mute `−10000`) |
| `0x26930` | `FUN_510a6930` | SetPosition → `this+0xbc = |vec|` |
| `0x2176f` | `FUN_510a176f` | `sqrt(x²+y²+z²)` |
| `0x25950` | `FUN_510a5950` | cone gain (`+0xe0`) |
| `0x24000` | `FUN_510a4000` | commit параметров (dirty mask) |
| `0x10c8` / `0x1284` / `0x115c` | vtables | CSw3d / CMultiPan / C3d |

Константы (VA → значение):

| VA | RVA | тип | значение | роль |
|---|---|---|---|---|
| `0x51091078` | `0x11078` | float | `1.0e9` | default maxDistance |
| `0x51090f5c` | `0xf5c` | float | `1.0` | default cone orient z |
| `0x51091050` | `0x11050` | double | `602.059991328` | `2000·log10(2)` distance→дБ·100 |
| `0x51091048` | `0x11048` | double | `301.029995664` | `1000·log10(2)` pan→дБ·100 |
| `0x51091038` | `0x11038` | float | `2.5` | near-field порог |
| `0x51091010` | `0x11010` | double | `2.5` | near-field порог (r) |
| `0x51091028` | `0x11028` | double | `5.0` | near-field делитель |
| `0x51090fe8` | `0xfe8` | double | `0.5` | near-field offset |
| `0x51091018` | `0x11018` | double | `π` | сдвиг угла |
| `0x51091030` | `0x11030` | double | `2π` | wrap |
| `0x51091088` | `0x11088` | double | `−π` | wrap |
| `0x51091020` | `0x11020` | double | `4.0` | начальный минимум поиска |
| `0x51091090` | `0x11090` | double | `−4.0` | инициализация поиска |
| `0x51090ff8` | `0xff8` | double | `1.0` | `1+tan` |
| `0x51090fb8` | `0xfb8` | double | `1e-5` | epsilon |

> Замечание: часть констант используется как `double` (x87 `fld qword`),
> поэтому чтение как `float` в младшем dword даёт `0.0`; значения выше —
> из корректного `double`-чтения и подтверждены дизассемблером.
