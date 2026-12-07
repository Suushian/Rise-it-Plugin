# Phase 4 Report — RiseIt (v2 Redesign)

## خلاصه
- **فاز:** فاز ۴ — بازطراحی کامل و صیقل UI/UX پرچم‌دار (`docs/05-roadmap.md` و `docs/04-ux-spec.md`)
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **سوابق Pass 1 (تأیید عملکردی توسط کاربر، درخواست بازطراحی بصری):**
  - کد: `95b334e` | گزارش: `59232b4` | CI `#47841533105` (`success` در `5m32s`، آرتیفکت `16070071369`).
  - کاربر در FL Studio 26 تأیید کرد همه قابلیت‌ها عالی کار می‌کنند، اما ظاهر مسطح Pass 1 را نپسندید و خواستار **بازطراحی اساسی بصری، تغییر چیدمان (layout) و انیمیشن‌های روان** بر اساس ۳ تصویر مرجع سخت‌افزاری/VST شد.
- **کامیت‌های Pass 2 (v2 Redesign):**
  - `d9ea812` — بازطراحی کامل رابط کاربری (پالت obsidian-navy + electric cyan، ناب‌های سه‌بعدی با رینگ LED نقطه‌ای و سایه، کپسول عمودی قهرمان `INTENSITY` با نمایشگر ۷-سگمنت LED، نوارهای سگمنت شیشه‌ای backlit با لغزش روان، اسیلوسکوپ شیشه‌ای با دو منحنی درخشان `Pitch` و `Filter`، **VU Meter آنالوگ زنده استریو** متصل به peak اتمیک `PreviewPlayer`، **مرورگر ۳-ستونه Preset** با جستجو و علاقه‌مندی‌ها، انیمیشن‌های `60 Hz`).
  - `0e3ac30` — هم‌ترازی نام فیلد و sanitize با `SettingsManager`.
  - `15b5166` (`15b516628d8658bbf0d29ac6a032a3beff3b523a`) — اصلاح ترتیب مقداردهی اولیه (`setResizable` / `setResizeLimits` / `setSize` در انتهای constructor پس از ساخت `unique_ptr`ها)، گارد ابعاد در `resized()`/`paint()`، و تنظیم دقیق هندسه نمایشگر LED و گرادیان‌ها.
- **CI نهایی (Windows MSVC x64):** Run **[`#47856821793`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47856821793)** (`success` در `5m44s`، Job `146759923988`).
- **آرتیفکت VST3:** **`RiseIt-Windows-x64-VST3`** — ID: **`16075483300`** (`4,591,156` بایت ≈ `4.38 MiB`، `/MT`).
- **دانلود مستقیم آرتیفکت v2:** `https://github.com/Suushian/Rise-it-Plugin/actions/runs/47856821793/artifacts/16075483300`
- **وضعیت کلی:** **`PARTIAL`** *(تمامی بررسی‌های خودکار — کامپایل strict روی Linux GCC و Windows MSVC، **`34/34`** test case / **`11,151/11,151`** assertion در Windows `doctest`، بنچمارک **`16/16`**، ماتریس **`30/30 PASS`** و **`pluginval v1.0.4` سطح ۵** — **`PASS`** شدند؛ در انتظار **بررسی بصری v2، تست انیمیشن‌ها/Preset Browser/VU Meter و مقیاس DPI (`100%–200%`) در FL Studio 26 روی Windows 11 x64** توسط کاربر).*

> **تغییرناپذیری State:** فرمت `RSIT` v1 (FLAC + JSON `schemaVersion = 2`) و DSP آفلاین دست‌نخورده باقی ماندند؛ تنها دو شمارنده اتمیک lock-free (`peakLeft_`, `peakRight_`) در `PreviewPlayer` برای نمایش زنده عقربه VU اضافه شده است.

## محیط تست
- **Linux (Unit Tests / Static Audit):** Debian 12 x86_64، `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror -pthread`).
- **Windows CI Build:** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`، Release)، Run [`#47856821793`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47856821793).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6` (`654bdbc7`)، `signalsmith-stretch 1.4.0` (`a670068d`)، `signalsmith-linear 0.6.4` (`de55e6a5`)، `doctest v2.5.3` (`2d0a9359`).
- **سیستم هدف کاربر (در انتظار تأیید نهایی):** Windows 11 x64 + FL Studio 26.

## تغییرات کلیدی در Phase 4 v2

### ۱. پالت Obsidian-Navy + Electric Cyan با تضمین WCAG 2.1 AA+/AAA (`src/common/PaletteTokens.h`)
همه ۴ لایه سطحی (`kWell #090c14`، `kBg #0f121c`، `kSurface #151926`، `kSurfaceAlt #1c2233`) و ۱۰ رنگ پیش‌زمینه به‌همراه متن تیره روی کلیدهای نورانی (`kTextOnAccent #05111d`) در `tests/test_phase4.cpp` به‌صورت خودکار تأیید می‌شوند:

| توکن | کد Hex | `kWell` (`#090c14`) | `kBg` (`#0f121c`) | `kSurface` (`#151926`) | `kSurfaceAlt` (`#1c2233`) | وضعیت |
|------|--------|---------------------|-------------------|------------------------|---------------------------|-------|
| `kTextPrimary` | `#f0f6fc` | `17.96:1` | `17.17:1` | `16.09:1` | `14.55:1` | **AAA** |
| `kTextMuted` | `#a5b6cf` | `9.49:1` | `9.07:1` | `8.50:1` | `7.69:1` | **AAA** |
| `kTextLabel` | `#8ea2bf` | `7.51:1` | `7.18:1` | `6.73:1` | `6.09:1` | **AA+** |
| `kTextDim` | `#7f93b0` | `6.24:1` | `5.97:1` | `5.59:1` | `5.05:1` | **AA** |
| `kAccent` | `#22c8ff` | `10.03:1` | `9.59:1` | `8.99:1` | `8.13:1` | **AAA** |
| `kAccentText` | `#7de2ff` | `13.21:1` | `12.63:1` | `11.84:1` | `10.70:1` | **AAA** |
| `kCurveAlt` | `#ff8c66` | `8.56:1` | `8.18:1` | `7.67:1` | `6.93:1` | **AA+** |
| `kOk` | `#34d399` | `10.17:1` | `9.72:1` | `9.11:1` | `8.24:1` | **AAA** |
| `kWarn` | `#fbbf24` | `11.71:1` | `11.20:1` | `10.49:1` | `9.49:1` | **AAA** |
| `kDanger` | `#f87171` | `7.07:1` | `6.76:1` | `6.33:1` | `5.73:1` | **AA** |

- **متن تیره روی دکمه‌های Backlit LED (`kTextOnAccent #05111d`):** روی `kAccent` (`#22c8ff`) برابر **`9.76:1`**، روی `kAccentText` (`#7de2ff`) برابر **`12.85:1`** و روی `kOk` (`#34d399`) برابر **`9.89:1`** — همگی **WCAG AAA**.

### ۲. چیدمان نامتقارن جدید پرچم‌دار (`src/plugin/PluginEditor.{h,cpp}`)
ابعاد جدید: **`940 × 624`** (بسته) / **`940 × 788`** (کشوی Advanced باز)؛ حداقل **`840 × 568`** / **`840 × 732`**. بودجه سطح اول (`7` ماکروی صدا + `4` سوئیچ فشرده) کاملاً حفظ شده است:
- **Header (`52 px`):** نشان نورانی برند `RiseIt v0.1.0` | دکمه‌های گام سریع `[<]` `[>]` + قرص تعاملی `PresetPillButton` (بازکننده مرورگر ۳-ستونه با کلیک یا کلید `P`) | نمایشگر کسر میزان و نرخ نمونه‌برداری | pill شیشه‌ای `BPM` | کلید `SYNC` | آیکون چرخ‌دنده `Settings`.
- **نوار Oscilloscope بالایی (`142 px` — `WaveformView`):** قاب شیشه‌ای تیره با شبکه مختصات ظریف سینتی‌سایزر، نمایش دولایه **Peak + RMS** درخشان، **دو منحنی نورانی زنده هم‌زمان** (`Pitch` فیروزه‌ای `#22c8ff` + `Filter` مرجانی `#ff8c66` با گره درخشان پایانی)، دستگیره‌های لیزری Start/End با هاله hover، خط playhead لیزری با دنباله محوشونده و افکت **shimmer** حین `Rendering`.
- **نوارهای Backlit لغزان (`BARS 1|2|4|8|16` و `BATCH 1x|3x|5x`):** ریل شیشه‌ای فرورفته با بلوک فیروزه‌ای مات نورانی که هنگام تغییر گزینه به‌نرمی می‌لغزد + نمایشگر ساعت خروجی (`OUT 00:07.50`).
- **عرشه کنترل ۳-ستونه:**
  - **چپ (`IntensityCapsule` — الهام از مرجع `BIG KNOB`):** کپسول عمودی فرورفته (stadium pill) شامل **نمایشگر ۷-سگمنت LED برداری درخشان (`000–100`)** با سگمنت‌های خاموش محو (ghost segments) در بالا + **ناب قهرمان بزرگ** با بافت فلزی مخروطی brushed، رینگ LED ضخیم فیروزه‌ای و نقطه مرجع preset.
  - **مرکز (شبکه `2 × 3` ناب‌های سخت‌افزاری):** `PITCH`، `STUTTER`، `FILTER` / `SPACE`، `WIDTH`، `LEVEL` — هر ناب دارای سایه سه‌بعدی نرم، **رینگ ۲۷-نقطه‌ای LED درخشان**، انعکاس نور فیروزه‌ای روی لبه بالا-چپ، نقطه نشانگر LED درخشان، و نقطه مرجع preset به رنگ مرجانی.
  - **راست (ستون سوئیچ‌ها + متر زنده):** نوارهای backlit برای `MODE (Stretch|Tape)`، `END (Cut|Ring)` (+ اسلایدر `TAIL` هنگام `Ring`)، `NOISE (Off|White|Pink)` و در پایین **`MiniVuMeter` شیشه‌ای آنالوگ**.

### ۳. ماژول‌های جدید UI و تلِمتری Lock-Free (`src/ui/HardwareWidgets.{h,cpp}`, `src/ui/PresetBrowserOverlay.{h,cpp}`, `src/dsp/PreviewPlayer.{h,cpp}`)
- **`MiniVuMeter` + `PreviewPlayer` اتمیک:** افزودن `peakLeft_` و `peakRight_` (`std::atomic<float>` با `memory_order_relaxed`، صفر lock و صفر allocation روی audio thread). عقربه آنالوگ و باریکه‌های استریو `L/R` در طول `Preview` با بالستیک واقعی (حمله سریع / افت نرم) و `peak hold` حرکت می‌کنند؛ در حالت `Rendering` پیشرفت رندر و در حالت `Ready` مقدار **True-Peak (`-X.X dBTP`)** را نمایش می‌دهند.
- **`PresetBrowserOverlay` (مرورگر ۳-ستونه تاریک VST):**
  - نوار بالا: فیلتر علاقه‌مندی‌ها (`★`)، جستجوی آنی زنده، دکمه‌های `+ Save`، `Load...`، `Folder` و `×` (آیکون‌های برداری pure-ASCII در `paintOverChildren`).
  - **ستون ۱ (`CATEGORY`):** دسته‌بندی خودکار `12` preset کارخانه‌ای + `User` با بنر گرادیانی فیروزه‌ای-نیلی روی ردیف فعال و شمارنده دو‌رقمی.
  - **ستون ۲ (`ATTRIBUTE`):** فیلتر سریع ویژگی‌ها (`All Styles`, `Stretch Mode`, `Tape Mode`, `Cut Drop`, `Ring Tail`, `Stutter Roll`, `Space / Wash`, `Noise Layer`, `Pitch Climb`) با شمارنده زنده و نوار عمودی فیروزه‌ای.
  - **ستون ۳ (`PRESET`):** ستاره علاقه‌مندی قابل کلیک (ذخیره‌سازی اتمیک در `%APPDATA%/RiseIt/favorites.txt`)، شماره ۳-رقمی (`001..`)، اعمال فوری با تک‌کلیک، اعمال و بستن با دابل‌کلیک یا `Enter`، ناوبری `Up`/`Down`/`Esc` و اسکرول ماوس.
  - **فوتر اطلاعات:** نمایش توضیح موسیقایی و تگ‌های کلیدی preset انتخابی یا زیر ماوس (`Stretch | +12 st | Ring 1.8s | ...`).
- **`ExternalDragButton` و `SettingsOverlay` ارتقایافته:**
  - دکمه `Drag WAV to Playlist` در حالت `Ready` به‌شکل کارت فیروزه‌ای مات نورانی (متن `#05111d` با کنتراست AAA)، در `Dragging` زمردی، و در `Stale` قفل‌شده با آیکون قفل کهربایی (`AD-12`).
  - پنجره `Settings` با پنل شیشه‌ای تیره، انیمیشن باز/بسته شدن نرم و نوار backlit برای `UI Scale (100% | 125% | 150% | 200%)`.

### ۴. سیستم انیمیشن `60 Hz` با مصرف CPU نزدیک به صفر در حالت بیکار
- تابع دمپینگ مستقل از نرخ فریم (`dampTowards` = `1 - exp(-k * dt)`):
  - حرکت موتورایز نرم تمام ناب‌ها و `IntensityCapsule` هنگام تغییر Preset یا Reset.
  - لغزش نرم بلوک LED داخل `BacklitSegmentBar`ها.
  - هاله نرم `hover` روی ناب‌ها، دستگیره‌های Waveform و دکمه `Drag`.
  - باز/بسته شدن fade + slide برای `PresetBrowserOverlay` و `SettingsOverlay`.
  - fade نرم کنترل‌های کشوی `Advanced` پس از یک `setSize()` واحد (بدون flicker پنجره HWND در FL Studio 26).
  - حرکت زنده عقربه `MiniVuMeter` و نوار shimmer هنگام رندر.
- **بازرسم انتخابی:** هر ویجت تنها زمانی `repaint()` می‌شود که مقدار انیمیشن آن واقعاً تغییر کرده باشد.

### ۵. میانبرهای کیبورد (بدون تداخل با `TextEditor`)
| میانبر | عملکرد |
|--------|--------|
| `P` | باز / بسته کردن مرورگر ۳-ستونه `Preset Browser` |
| `Space` | شروع / توقف `Preview` |
| `Enter` یا `Ctrl+R` | اجرای `Render` / `Re-Render` |
| `Esc` | بستن `Preset Browser` / `Settings` یا لغو `Render` فعال |
| `Ctrl+O` | باز کردن پنجره `Browse` برای انتخاب سمپل |
| `A` | باز / بسته کردن کشوی `Advanced` |
| `1` – `5` | تغییر سریع طول رایز (`1 / 2 / 4 / 8 / 16` بار) |
| `Left` / `Right` *(روی Waveform)* | جابه‌جایی marker شروع (`Alt` = پایان، `Shift` = گام ۵×) |
| `R` / `Home` *(روی Waveform)* | ریست بازه به کل سمپل |
| `Up` / `Down` / `Enter` *(در Preset Browser)* | حرکت بین presetها و تأیید |

## خطاهای کشف و رفع‌شده حین CI
1. **Run `#47854682022` (کامیت `d9ea812`):** ۳ خطای نام‌گذاری با `SettingsManager.h` (`exportDirectory` به‌جای `exportDirectoryUtf8` و `SettingsManager::sanitize(...)` به‌جای `sanitizeUiScalePercent`) — تمام ماژول‌های جدید JUCE (`Theme.h`, `HardwareWidgets`, `PresetBrowserOverlay`, `WaveformView`, `ExternalDragButton`) از همان بار اول بدون خطا کامپایل شدند. در `0e3ac30` رفع شد و لیست نرخ نمونه‌برداری نیز با `SettingsManager::sanitize` (`Follow DAW`, `44,100 Hz`, `48,000 Hz`) هم‌تراز شد.
2. **Run `#47855291266` (کامیت `0e3ac30`):** `Build`، `doctest` (`34/34`)، `riseit_bench` و `--matrix` (`30/30`) همگی `PASS` شدند، اما `pluginval / Editor` کرش کرد. علت ریشه‌ای: فراخوانی `setResizeLimits(...)` در ابتدای constructor `RiseItAudioProcessorEditor` (پیش از ساخت `intensityCapsule_` و `MacroKnob`ها) به‌صورت خودکار `resized()` را صدا می‌زد و به `unique_ptr`های `nullptr` دسترسی پیدا می‌کرد. در `15b5166` هر سه فراخوانی `setResizable`/`setResizeLimits`/`setSize` به آخرین خطوط constructor منتقل و گاردهای دفاعی ابعاد/null اضافه شد → **`pluginval L5 SUCCESS`**.

## نتایج تست‌ها و Windows CI
- **ممیزی استاتیک:** `57` فایل `src/` و `5` فایل `tests/` همگی در `CMakeLists.txt` ثبت شده‌اند؛ **`0` بایت غیر-ASCII** در `src/plugin/` و `src/ui/` (`AD-11`)؛ توازن کامل `{ } ( ) [ ]`؛ بدون نشت نام کاربری ویندوز؛ `sliderMenus_` پس از تمام `juce::Slider`ها تعریف شده و `setSize()` آخرین دستور constructor است.
- **Linux GCC 12.2.0 (`-Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror`):** `0` warning، **`33/33`** test case، **`11,149/11,149`** assertion — **`PASS`** *(شامل هر ۵ تست `test_phase4.cpp`: کنتراست ۴ سطح + `kTextOnAccent` + `kCurveAlt`، `WaveformBucket`، `SettingsManager` UI scale، یکنواختی منحنی‌ها، و `PreviewPlayer` atomic peak readouts).*
- **Windows MSVC x64 CI — Run [`#47856821793`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47856821793) (`success` در `5m44s`، Job `146759923988`):**
  - `doctest`: **`34/34`** test case، **`11,151/11,151`** assertion — **`PASS`**
  - `riseit_bench` (`16/16` کامل و بدون برش): **`PASS`**
    - `1s | 4 bar @ 128 Stretch`: `208.8 ms` (`35.9x RT`) | `Tape`: `114.4 ms` (`65.6x RT`)
    - `60s | 16 bar @ 70 Stretch`: `1577.0 ms` (`34.8x RT`) | `Tape`: `850.0 ms` (`64.5x RT`)
    - `4s hot | limit`: `225.1 ms` (`33.3x RT`, `-1.06 dBTP`)
    - `Preset: Vocal Lift` (`9.30 s`): **`314.3 ms` (`29.6x RT`)**
    - `Preset: Drum Roll 1/64` (`5.52 s`): **`252.9 ms` (`21.8x RT`)**
    - `Preset: Air Wash Ring` (`17.98 s`): **`745.6 ms` (`24.1x RT`)**
    - `Preset: Hyper Tape +24` (`6.40 s`): **`287.2 ms` (`22.3x RT`)**
    - `Peak process RSS`: **`115.3 MB`** (`NFR-07 < 300 MB`)
  - `riseit_bench.exe --matrix`: **`30/30 PASS`** (`Peak RSS: 26.6 MB`)
  - `pluginval v1.0.4` سطح ۵ (شامل `Editor`، `Audio processing`، `Plugin state`، `Automation`، `Editor Automation`، `vst3 validator` و Bus layout): **`SUCCESS`**
  - آرتیفکت **`RiseIt-Windows-x64-VST3`**: ID **`16075483300`** (`4,591,156` بایت ≈ `4.38 MiB`، `/MT`).

## چک‌لیست تست دستی کاربر در FL Studio 26 (Windows 11 x64)
1. **نصب:** دانلود و استخراج آرتیفکت **`16075483300`** و جایگزینی `RiseIt.vst3` (یا اجرا با `tools/install-vst3.ps1`).
2. **ظاهر و چیدمان جدید:** بررسی بدنه obsidian-navy، کپسول قهرمان `INTENSITY` با عدد ۷-سگمنت LED درخشان و ناب بزرگ، شبکه `2×3` ناب‌های با رینگ ۲۷-نقطه‌ای LED، اسیلوسکوپ شیشه‌ای با دو منحنی `Pitch` (فیروزه‌ای) و `Filter` (مرجانی)، و نوارهای backlit (`BARS`, `BATCH`, `MODE`, `END`, `NOISE`).
3. **انیمیشن‌های روان (`60 Hz`):**
   - جابه‌جایی سریع بین presetها با `[<]` / `[>]` و مشاهده حرکت موتورایز ناب‌ها و نمایشگر LED.
   - کلیک روی `BARS` / `MODE` / `END` / `NOISE` و مشاهده لغزش بلوک فیروزه‌ای backlit.
   - باز کردن کشوی `Advanced` (`A`) و بررسی fade نرم بدون flicker پنجره.
4. **مرورگر ۳-ستونه Preset (`P` یا کلیک روی pill هدر):** تست جستجو، فیلتر `Category` و `Attribute`، ستاره‌دار کردن یک preset (و بستن/باز کردن دوباره برای بررسی ذخیره در `favorites.txt`)، تک‌کلیک برای اعمال فوری و دابل‌کلیک/`Esc` برای بستن.
5. **VU Meter زنده:** پخش `Preview Riser` / `Preview Source` (`Space`) و بررسی حرکت روان عقربه آنالوگ و باریکه‌های استریو `L/R` به‌همراه نمایش `dBTP` در حالت `Ready`.
6. **مقیاس DPI و `AD-12`:** تست `100% / 125% / 150% / 200%` در `Settings`، تست قفل بودن `Drag` در حالت `Stale` و راست‌کلیک روی ناب‌ها/Waveform/Drag.

## محدودیت‌های شناخته‌شده و مرحله بعد
- وضعیت فاز ۴ تا زمان دریافت **تأیید بصری، انیمیشن و DPI شما در FL Studio 26** به‌صورت **`PARTIAL`** باقی می‌ماند و مرج PR یا شروع **فاز ۵** تنها پس از تأیید شما انجام می‌شود.
- به دلیل headless بودن محیط Linux و Windows CI، امکان ثبت اسکرین‌شات واقعی از FL Studio 26 تنها روی سیستم شما وجود دارد.
