# P8d — DS3D distance attenuation + stereo pan (research)

Дата: 2026-12-10 (rev.2 — gate-escalation fix). Статус: research-гейт для
Tasks 2–3 / D-123. Источник истины — оригинальные бинарники (`dsound.dll`,
`dare.dll`/`Client.dll`). Wine `dlls/dsound/sound3d.c` — **только
кросс-проверка**; его pan-закон (equal-power) НЕ используется (см. §6, §8).

Итог: distance-формула и pan-закон **извлечены из Microsoft `dsound.dll`**:

- Distance: `gain = minDist / (minDist + rolloff·(d−minDist))`, `gain=1` при
  `d≤min`, `d>max` → тишина. Совпадает с Wine.
- Pan (`CMultiPan3dObject`): два ближайших спикера, **тангенциальный
  constant-amplitude закон** `t = tan((A/(A+B))·π/2)`, `g_neg = w/(1+t)`,
  `g_pos = w·t/(1+t)` (сумма `= w`), плюс near-field blend (`w=r/5+0.5`)
  при горизонтальном радиусе `r<2.5` с двумя проходами. Wine здесь
  **отличается** (equal-power `sqrt`); заменять MS-закон на Wine нельзя.

---

## 1. Бинарники и метаданные

| файл | SHA-256 | версия | ImageBase |
|---|---|---|---|
| `C:\Windows\SysWOW64\dsound.dll` | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `10.0.22000.2176 (WinBuild.160101.0800)` | `0x51080000` |
| `I:\Games\Златогорье-2\dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | — | `0x10000000` |

Инструменты: Ghidra 12.1.4 headless (импорт/декомпиляция), `llvm-objdump`
(дизассемблер, обязателен для x87/регистровых аргументов), `Get-FileHash`.
Все VA ниже: `RVA = VA − 0x51080000`.

Как оригинал доходит до DS3D (из `docs/research/p8c-positional-audio.md`,
spec §3): `DARE_ChannelSet3DAttributes` (RVA `0x8d70`) → методы
`IDirectSound3DBuffer`; `DARE_Apply3D` (RVA `0x5c20`) → `CommitDeferredSettings`;
`DARE_Set3DFactors` (RVA `0x5d70`) пропускает `<0`; клиент шлёт
`Set3DFactors(-1,1,1)`, `ChannelSet3DAttributes(...,360,360,100)`.
⇒ затухание/панорама считаются внутри DirectSound3D.

---

## 2. Классы и vtable-ы (Ghidra)

Строки классов (`FindStrings.java`), xref (`Xrefs.java`):

| строка | VA | RVA | xref |
|---|---|---|---|
| `Constructing CSw3dObject` | `0x5108716c` | `0x716c` | `FUN_510a5fa7+0x36` |
| `Constructing CMultiPan3dObject` | `0x510872dc` | `0x72dc` | `FUN_510a5fa7+0x64` |

`FUN_510a5fa7` (RVA `0x25fa7`) — комбинированный конструктор:
`FUN_510a37da` (C3dObject) → vtable `PTR_FUN_510810c8` (CSw3dObject) →
vtable `PTR_FUN_51081284` (CMultiPan3dObject).

Иерархия: `C3dObject` (vtable `PTR_FUN_5108115c`, RVA `0x115c`) →
`CSw3dObject` (RVA `0x10c8`) → `CMultiPan3dObject` (RVA `0x1284`).
`DumpVtable.java` подтвердил перекрытия слотов (0, 24, 26, 35, 36, 37, 39, 40…).

`C3dObject` (`FUN_510a37da`, RVA `0x237da`) хранит DS3DBUFFER двумя копиями:
«активные» `0x08..0x16` (байты `0x20..0x58`) и «отложенные» `0x18..0x26`;
`Commit` (`FUN_510a4000`, RVA `0x24000`; `FUN_510a42a0`, RVA `0x242a0`)
копирует по битовой маске dirty `0x27`. Активные поля:

| поле | байт | смысл | дефолт в ctor |
|---|---|---|---|
| `[0x08..0x0a]` | `0x20` | velocity | `0,0,0` |
| `[0x0b..0x0d]` | `0x2c` | position | `0,0,0` |
| `[0x0e],[0x0f]` | `0x38`,`0x3c` | cone inside/outside angle | `0x168`=`360` |
| `[0x10..0x12]` | `0x40` | cone orientation | `(0,0,1)` |
| `[0x13]` | `0x4c` | cone outside volume | `0` |
| `[0x14]` | `0x50` | **min distance** | `0x3f800000`=`1.0f` |
| `[0x15]` | `0x54` | **max distance** | `0x51091078`=`1.0e9f` |
| `[0x16]` | `0x58` | mode (`0`=NORMAL,`2`=HEADRELATIVE) | `0` |

`CMultiPan3dObject` дополнительно: `+0xbc` — 3D-расстояние; `+0xd4` — флаг
«вышли за max»; `+0xe8` — distance gain; `+0xe0` — cone gain;
`+0xec`=`+0x14` — указатель на листенер/устройство (поля: `+0x5c`
rolloff, `+0xac` число спикеров, `+0xb0` массив углов спикеров `double[]`);
`+0xf4` — аддитивный offset громкости; `+0xf8` — float-фактор;
`+0xfc/+0x100/+0x104` — позиция источника; `+0x108…` — линейные gain по
спикерам.

---

## 3. Distance attenuation (вычисление gain)

`FUN_510a5ec0` (RVA `0x25ec0`) — пересчёт дистанционного gain в `this+0xe8`
(декомпиляция `cluster3d.c`; контроль по `llvm-objdump`):

```
fVar1 = *(float *)(this + 0xbc);                      // d (см. §4)
fVar2 = *(float *)(this + 0x54);                      // maxDistance
bVar3 = (fVar2 < fVar1);                              // d > max
if (bVar3) { *(0xbc) = fVar2; fVar1 = fVar2; }        // clamp d = max
*(uint *)(this + 0xd4) = bVar3;                       // out-of-range flag

if (*(int *)(this + 0x14) == 0) local_10 = 1.0f;      // нет листенера → rolloff 1
else  local_10 = *(float *)(*(int *)(this + 0x14) + 0x5c);  // rolloff factor
fVar2 = *(float *)(this + 0x50);                      // minDistance

if (fVar1 <= fVar2 || local_10 <= 0.0f)  gain = 1.0f;
else  gain = fVar2 / ((fVar1 - fVar2) * local_10 + fVar2);   // min/(min+rolloff*(d-min))
*(float *)(this + 0xe8) = gain;
```

⇒ `d ≤ min` → `1`; иначе
`gain(d) = minDistance / (minDistance + rolloffFactor·(d − minDistance))`.
При `rolloff=1` это `min/d` — inverse-distance, −6.02 дБ на удвоение.
`min`/`max` — буфер `+0x50`/`+0x54`; `rolloff` — листенер `+0x5c`
(клиент: `1`). В игре `min`=field6 (`≈3.4..4.1` клетки), `max`=field7
(`≈50..64`).

### 3.1 Гейт `d > max`

`FUN_510a635e` (RVA `0x2635e`): если флаг `0xd4` (или
`(distance gain +0xe8)·(cone gain +0xe0) ≤ 0`), вернуть `−10000`
(сотые доли дБ, т.е. −100 дБ ≈ тишина); иначе
`ftol(602.059991328·log2(0xe8·0xe0)) − 500` (сотые доли дБ амплитуды;
`0x51091050`=`602.05999`=`2000·log10(2)`; `−500` — фиксированный внутренний
сдвиг, на форму кривой не влияет). Значит Microsoft при `d>max`
**мьютит** (не клампит), независимо от `DSBCAPS_MUTE3DATMAXDISTANCE`.

---

## 4. 3D-расстояние

`FUN_510a6930` (RVA `0x26930`, SetPosition, декомпиляция `sw3d.c`) копирует
3 float из аргумента в `+0xfc/+0x100/+0x104` и, если вектор не нулевой,
кладёт в `+0xbc` `FUN_510a176f(arg)`. `FUN_510a176f` (RVA `0x2176f`,
`llvm-objdump` подтвердил):

```
fld [ecx]; fld [ecx+8]; fld [ecx+4]
; f = x*x; ... ; f = x*x + z*z; f = f + y*y; call sqrtf
return sqrt(x*x + y*y + z*z)
```

⇒ `d = sqrt(x²+y²+z²)` (евклидова длина 3D-вектора, включая `z`;
listener `z=1.5`, источник `z=0`). В NORMAL позиция — уже
`source−listener`; в HEADRELATIVE — сам вектор.

---

## 5. Панорама — Microsoft `CMultiPan3dObject` (извлечено)

### 5.1 Вход и азимут (`FUN_510a610e`, RVA `0x2610e`)

`FUN_510a610e` читает позицию источника из `+0xfc` (компонент x) и
`+0x104` (компонент z) и берёт азимут `atan2` (disasm `0x510a612f`
`fld [esi+0xfc]`, `0x510a6138` `fld [esi+0x104]`, вызов `atan2`
`@0x5109a2d0`). Вертикальная составляющая (`+0x100`) в азимут/near-field
**не входит**.

Отображение мира в listener-space. Ориентация листенера в игре:
front `F=(0,−1,0)`, top `T=(0,0,1)` (`docs/research/p8c-positional-audio.md`).
Right = `+(1,0,0)` (ибо `F×T=(−1,0,0)` — это left). Для мирового смещения
`D=(dx,dy,dz)`:

```
x_ms = D·right   = dx
z_ms = D·forward = −dy          (в disasm это слоты +0xfc и +0x104)
azimuth = atan2(x_ms, z_ms)
```

Проверка кардиналов (disasm-слоты `+0xfc/+0x104`): north `D=(0,−5)` →
`atan2(0,+5)=0`; east `(5,0)` → `+π/2`; west `(−5,0)` → `−π/2`;
south `(0,5)` → `π`. (Это derivation from ориентации; сама запись
`world→+0xfc/+0x104` делается слоем выше и отдельно не дизассемблирована —
см. §8 Open.)

### 5.2 Вес и near-field (`FUN_510a610e`)

```
if (|x_ms| < 1e-5 && |z_ms| < 1e-5)              // 0x51090fb8 = 1e-5
    gains[all speakers] = 1/nSpeakers            // идеальный центр
else {
    w    = 1.0
    near = false
    r    = sqrt(x_ms*x_ms + z_ms*z_ms)           // ГОРИЗОНТАЛЬНЫЙ радиус
    if (!(|x_ms|>=2.5 || |z_ms|>=2.5)) {         // 0x51091038(float)/0x51091010(double)=2.5
        if (r < 2.5) { w = r/5.0 + 0.5;          // 0x51091028=5.0, 0x51090fe8=0.5
                       near = true; }
    }
    FUN_510a656d(this, n, gains, w, azimuth);    // pass 1
    if (near) {
        FUN_510a656d(this, n, gains, 1-w, azimuth + π);   // pass 2 (0x51091018=π)
    }
}
```

Важно: near-field включается по **горизонтальному** радиусу
`r = sqrt(x_ms²+z_ms²)` (НЕ по `minDist` и НЕ по 3D-`d`). Один источник
`d>min` может иметь `r<2.5` (например, прямо над/под листенером или близко
по горизонтали) — тогда blend сработает.

### 5.3 Тангенциальный закон двух спикеров (`FUN_510a656d`, RVA `0x2656d`)

Массив углов спикеров — `double[]` по `(*(this+0xec))+0xb0`, число —
`+0xac`. Алгоритм (декомпиляция `pan.c` + `llvm-objdump`
`0x510a656d–0x510a670f`, ключевая последовательность
`0x510a66bc–0x510a66e7`):

1. Для каждого спикера `i`: `Δ_i = wrap_to_(−π,π](azimuth − angle_i)`
   (disasm: `fsub`; `>π → −=2π`; `<−π → +=2π`).
2. Выбрать спикер с ближайшей отрицательной `Δ` (`iVar8`, «negative
   side») и с ближайшей положительной `Δ` (`iVar6`, «positive side»).
   `A=|Δ_neg|`, `B=|Δ_pos|` (обе — абсолюты, `fchs` при необходимости).
3. Если `A < 1e-5` → весь вес `w` идёт на negative-side спикер.
   Иначе если `B < 1e-5` → весь `w` на positive-side.
   Иначе (disasm `0x510a66bc`):

```
st = A * (π/2);  st = st / (A + B)        // fmul [0x51091000=π/2]; fdivrp
t  = tan( (A/(A+B))·π/2 )                 // call tan @0x5109a324
g_neg += w / (1 + t)                       // fld 1.0; fadd; fdivr w
g_pos += w * t / (1 + t)                   // fmulp; fadd
```

Сумма добавки `= w/(1+t) + w·t/(1+t) = w` — **constant-amplitude**
(не equal-power). Константы: `0x51091000`=`π/2` (`1.57079637`),
`0x51090ff8`=`1.0`, `0x51091018`=`π`, `0x51091030`=`2π`,
`0x51091088`=`−π`, `0x51091020`=`4.0`, `0x51091090`=`−4.0`,
`0x51090fb8`=`1e-5`.

После распределения линейные gain переводятся в сотые доли дБ:
`301.029995664·log2(g)`, `0 → −10000` (`0x51091048`=`301.02999`=`1000·log10(2)`).

### 5.4 Геометрия спикеров

MS берёт углы из реальной конфигурации листенера (`owner+0xb0`, count
`owner+0xac`) — результат `SetSpeakerConfig`. **Порт предполагает
default stereo wide: `[−90°,+90°]`** (L=`−π/2`, R=`+π/2`). Это
**допущение**, а не извлечённая из бинарника геометрия пользователя
(см. §8 Open).

---

## 6. Кросс-проверка Wine `DSOUND_Calc3DBuffer` (НЕ используется как pan)

`dlls/dsound/sound3d.c` (master):

```
if (flDistance > flMaxDistance) { MUTE3DATMAXDISTANCE ? mute : flDistance = flMaxDistance; }
if (flDistance < flMinDistance) flDistance = flMinDistance;
flDistance = flMinDistance + (flDistance - flMinDistance) * flRolloffFactor;
lVolume -= log10(flDistance/flMinDistance * flDistance/flMinDistance) * 1000;
ingain = pow(2.0, lVolume / 600.0) * 0xffff;    // амплитуда ∝ min/flDistance
...
a = (flAngle - speaker_angles[i]) / (speaker_angles[i+1] - speaker_angles[i]);
gain[i] = sqrtf(1.0f - a);  gain[i+1] = sqrtf(a);   // EQUAL-POWER
```

Сравнение:

| аспект | Microsoft `CMultiPan` | Wine `DSOUND_Calc3DBuffer` | совпадает? |
|---|---|---|---|
| distance gain | `min/(min+rolloff(d−min))`, `d≤min→1` | то же | **да** |
| `d>max` | всегда mute (`−10000`) | clamp, mute только при `MUTE3DATMAXDISTANCE` | **нет** |
| pan-закон | tangent `w/(1+t)`, `w·t/(1+t)`, `t=tan((A/(A+B))π/2)` | equal-power `sqrt(1−a)`, `sqrt(a)` | **нет** |
| front (2 spk ±90) | `L=R=0.5` | `L=R=0.7071` | **нет** |
| rear (180°) | `L=R=0.5` (wrap deltas) | `L=R=0.7071` (wraparound branch) | значения совпадают, реализация разная |
| near-field `r<2.5` | 2 прохода `w`, `1−w` | нет | **нет** |

Вывод: distance — общий; pan — **разный**. Порт обязан брать MS tangent law,
Wine — только как независимая проверка distance и как документация
расхождений.

---

## 7. Числовая таблица (MS oracle)

Stereo `[−90°,+90°]` (L/R), far `w=1` (`r≥2.5`), distance gain применён к
L/R (`d=min → gain=1`). L/R из §5.3; distance из §3.

| d / угол | gain | L | R | источник |
|---|---|---|---|---|
| d = min, front (0°) | 1.0 | 0.5 | 0.5 | dsound §3+§5.3 |
| d = 1.5·min, front | 0.6667 | 0.3333 | 0.3333 | dsound §3 (`m/1.5m`) |
| d = 2·min, front | 0.5 | 0.25 | 0.25 | dsound §3+§5.3 |
| d = max, front | min/max | min/max·0.5 | min/max·0.5 | dsound §3 |
| d > max | 0 | 0 | 0 | dsound §3.1 (mute) |
| d = min, east (+90°) | 1.0 | 0 | 1.0 | dsound §5.3 |
| d = min, west (−90°) | 1.0 | 1.0 | 0 | dsound §5.3 |
| d = min, north (0°) / south (180°) | 1.0 | 0.5 | 0.5 | dsound §5.3 |
| d = min, NE +45° | 1.0 | 0.2929 | 0.7071 | dsound §5.3 (`t=tan(π/8)`) |
| d = min, NW −45° | 1.0 | 0.7071 | 0.2929 | dsound §5.3 (`t=tan(3π/8)`) |
| d = min, SE +135° | 1.0 | 0.2929 | 0.7071 | dsound §5.3 |
| d = min, SW −135° | 1.0 | 0.7071 | 0.2929 | dsound §5.3 |

Проверка: сумма `L+R = gain` для всех строк (constant-amplitude), например
`0.2929+0.7071=1`. NE/SE симметричны (при двух спикерах ±90° знак `dx`
определяет громкую сторону; перед/зад неразличимы).

**Near-field (`r<2.5`, два прохода), gain=1, примеры:**

| источник / r | w=r/5+0.5 | pass1 | pass2 (angle+π, 1−w) | L | R |
|---|---|---|---|---|---|
| east, r=1.0 | 0.7 | east→R+=0.7 | west→L+=0.3 | 0.3 | 0.7 |
| east, r=2.0 | 0.9 | east→R+=0.9 | west→L+=0.1 | 0.1 | 0.9 |
| front, r=1.0 | 0.7 | front→L,R+=0.35 | south→L,R+=0.15 | 0.5 | 0.5 |

Т.е. near-field «размывает» источник на противоположную сторону; для
фронтального симметрия сохраняется.

---

## 8. Вывод для порта / D-123

- **Verified (MS):** distance §3/§4; pan-закон §5.3 (tangent, near-field,
  wrap, neg/pos-side) — подтверждён декомпиляцией и дизассемблером
  (`0x510a66bc-0x510a66e7`), численно сходится со всеми контрольными
  точками §7.
- **Assumed:** stereo-геометрия `[−90°,+90°]` (default); world→listener
  mapping `x_ms=dx, z_ms=−dy` (выведено из fixed listener orientation,
  согласуется с кардинальным atan2; сама запись слотом выше не
  дизассемблирована).
- **Wine — только кросс-проверка.** Pan НЕ equal-power; port берёт MS
  tangent law. Wine отличается: equal-power vs tangent; `d>max`
  (mute vs clamp); behind-source реализация (wrap deltas vs wraparound
  branch). Distance — совпадает.
- **Порт:** реализовать §3 (distance, gate `d≤max`, `d>max→0`) и §5
  (atan2(x_ms,z_ms), near-field два прохода, tangent-закон, stereo ±90).
- **Open:** реальная speaker-geometry пользователя (`owner+0xac/0xb0`);
  surround — обобщение через тот же tan-закон по соседним спикерам;
  world→listener transform (derivation, не отдельная инструкция); режим
  камеры 2.

---

## 9. Воспроизводимость

Скрипты Ghidra (temp, не коммитятся): `%TEMP%\dsound_rev\`
`FindStrings.java`, `Xrefs.java`, `DecompileAt.java`, `DumpVtable.java`,
`DumpFloats.java`, `DumpRange.java`. Исходники `DumpFloats.java` и
`DumpRange.java` (для чтения констант и кластерного дампа) — ниже.

```java
// DumpFloats.java — печатает int/float/double по каждому адресу
public class DumpFloats extends GhidraScript {
  public void run() throws Exception {
    Memory mem = currentProgram.getMemory();
    for (String arg : getScriptArgs()) {
      Address a = toAddr(arg);
      int iv = mem.getInt(a); float fv = Float.intBitsToFloat(iv);
      long lv = mem.getLong(a); double dv = Double.longBitsToDouble(lv);
      println("VAL " + a + " int=0x" + Integer.toHexString(iv) +
              " float=" + fv + " double=" + dv);
    }
  }
}
```

```java
// DumpRange.java — декомпилирует все функции с entry в [min,max) в файл
public class DumpRange extends GhidraScript {
  public void run() throws Exception {
    String[] args = getScriptArgs();
    FileWriter out = new FileWriter(args[0]);
    Address min = toAddr(args[1]), max = toAddr(args[2]);
    DecompInterface ifc = new DecompInterface();
    ifc.openProgram(currentProgram);
    FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
    int n = 0;
    while (it.hasNext()) {
      Function fn = it.next(); Address ep = fn.getEntryPoint();
      if (ep.compareTo(min) < 0 || ep.compareTo(max) >= 0) continue;
      DecompileResults res = ifc.decompileFunction(fn, 60, monitor);
      out.write("/* === " + fn.getName() + " @ " + ep + " === */\n");
      out.write(res != null && res.getDecompiledFunction() != null
                ? res.getDecompiledFunction().getC() : "/* decompile failed */\n");
      out.write("\n"); n++;
    }
    out.close(); println("DUMPED " + n + " functions");
  }
}
```

Точные команды (как выполнялись; артефакты на диске):

```powershell
$env:JAVA_HOME="I:\goldenland2dec\.local\toolchains\jdk-21.0.12.1+1"
$gh="I:\goldenland2dec\.local\toolchains\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat"
$proj="$env:TEMP\ghidra_dsound"; $sc="$env:TEMP\dsound_rev"
& $gh $proj dsound -import "C:\Windows\SysWOW64\dsound.dll" -overwrite
# строки/vtable:
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript FindStrings.java "Constructing CSw3dObject"
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript Xrefs.java 5108716c
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$sc\ctors.c" 510a5fa7
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpVtable.java 510810c8
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpVtable.java 51081284
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpVtable.java 5108115c
# декомпиляция групп (файл -> что содержит):
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$sc\math.c" 510a37da 510a3978 510a635e 510a610e 510a176f
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$sc\sw3d.c" 510a6080 510a6710 510a6770 510a6930 510a6420 510a6d70 510a6ea0 510a77c0 510a47a0 510a7830 510a6d00 510a6e20 510a3da0 510a3cc0 510a3bd0
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$sc\pan.c" 510a656d 510a3e80 510a4700 510a42a0 510a4000 510a41b0 510a4370 510a4300 510a3dd0
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpRange.java "$sc\cluster3d.c" 0x510a3000 0x510ac000   # 250 функций; здесь FUN_510a5ec0
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DumpFloats.java 51091078 51090f48 51090f4c 51090f50 51090f54 51090f58 51090f5c 51091038 51091010 51091028 51090fe8 51091018 51091020 51090fb8 51091090 51091088 51091030 51090ff8 51091048 51091050 51091000
# дизассемблер (проверка x87/регистровых аргументов):
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a656d --stop-address=0x510a6710 "C:\Windows\SysWOW64\dsound.dll"  # tan-law
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a6300 --stop-address=0x510a6420 "C:\Windows\SysWOW64\dsound.dll"  # gain->centibels
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a6930 --stop-address=0x510a6a30 "C:\Windows\SysWOW64\dsound.dll"  # SetPosition/magnitude
```

Где что лежит:

| функция | файл артефакта | причина |
|---|---|---|
| `FUN_510a5ec0` (**distance gain**) | `cluster3d.c` | входит в кластерный дамп 250 функций |
| `FUN_510a6930` (**SetPosition/|vec|**) | `sw3d.c` | отдельная декомпиляция vtable-методов |
| `FUN_510a610e` (pan) | `math.c` | вместе с distance/cone helper'ами |
| `FUN_510a656d` (tan-law) | `pan.c` | отдельная декомпиляция pan-хелпера |
| `FUN_510a176f` (sqrt) | `math.c` | рядом с cone |
| `FUN_510a635e` (gain→dB) | `math.c` | — |

RVA-сводка (VA − `0x51080000`):

| RVA | символ | роль |
|---|---|---|
| `0x237da` | `FUN_510a37da` | `C3dObject` ctor (дефолты DS3DBUFFER) |
| `0x25fa7` | `FUN_510a5fa7` | `CMultiPan3dObject` ctor |
| `0x25ec0` | `FUN_510a5ec0` | **distance gain** |
| `0x2610e` | `FUN_510a610e` | **pan: азимут + near-field** |
| `0x2656d` | `FUN_510a656d` | **pan: tan-law 2 спикеров** |
| `0x2635e` | `FUN_510a635e` | gain → сотые дБ (`602.06·log2 − 500`; mute `−10000`) |
| `0x26930` | `FUN_510a6930` | SetPosition → `+0xbc = |vec|` |
| `0x2176f` | `FUN_510a176f` | `sqrt(x²+y²+z²)` |
| `0x25950` | `FUN_510a5950` | cone gain (`+0xe0`) |
| `0x24000` | `FUN_510a4000` | commit параметров (dirty mask) |
| `0x10c8`/`0x1284`/`0x115c` | vtables | CSw3d / CMultiPan / C3d |

Константы (VA → `double`/`float`):

| VA | RVA | тип | значение | роль |
|---|---|---|---|---|
| `0x51091078` | `0x11078` | float | `1.0e9` | default maxDistance |
| `0x51090f5c` | `0xf5c` | float | `1.0` | default cone orient z |
| `0x51091000` | `0x11000` | double | `π/2` | tan-law нормировка |
| `0x51091050` | `0x11050` | double | `602.059991328` | `2000·log10(2)` distance→дБ·100 |
| `0x51091048` | `0x11048` | double | `301.029995664` | `1000·log10(2)` pan→дБ·100 |
| `0x51091038` | `0x11038` | float | `2.5` | near-field порог (x/z) |
| `0x51091010` | `0x11010` | double | `2.5` | near-field порог (r) |
| `0x51091028` | `0x11028` | double | `5.0` | near-field делитель |
| `0x51090fe8` | `0xfe8` | double | `0.5` | near-field offset |
| `0x51091018` | `0x11018` | double | `π` | сдвиг угла (pass2) |
| `0x51091030` | `0x11030` | double | `2π` | wrap |
| `0x51091088` | `0x11088` | double | `−π` | wrap |
| `0x51091020` | `0x11020` | double | `4.0` | стартовый минимум поиска |
| `0x51091090` | `0x11090` | double | `−4.0` | инициализация поиска |
| `0x51090ff8` | `0xff8` | double | `1.0` | `1+tan` |
| `0x51090fb8` | `0xfb8` | double | `1e-5` | epsilon / центр |

> Часть констант используется как `double` (x87 `fld qword`); чтение как
> `float` в младшем dword даёт `0.0`, поэтому значения выше — из
> `double`-чтения, подтверждены дизассемблером.
