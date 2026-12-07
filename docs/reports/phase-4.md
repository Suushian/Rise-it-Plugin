# Phase 4 Report — RiseIt (v3 Minimal Polish & Animations)

## خلاصه
- **فاز:** فاز ۴ — بازطراحی و صیقل UI/UX پرچم‌دار (`docs/05-roadmap.md` و `docs/04-ux-spec.md`)
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **تاریخچه نسخه‌های فاز ۴:**
  - **Pass 1 (تأیید عملکردی):** کد `95b334e` | گزارش `59232b4` | CI `#47841533105` (`success` در `5m32s`، آرتیفکت `16070071369`). کاربر در FL Studio 26 صحت عملکرد را تأیید کرد و خواستار بازطراحی اساسی بصری بر اساس ۳ تصویر مرجع سخت‌افزاری/VST شد.
  - **Pass 2 / v2 (بازطراحی پرچم‌دار):** کد `15b5166` (پس از `d9ea812`, `0e3ac30`) | گزارش `3f79dc5` | CI `#47856821793` (`success` در `5m44s`، آرتیفکت `16075483300`). کاربر در FL Studio 26 بهبود v2 را پسندید و درخواست کرد رابط کاربری **مدرن‌تر، مینیمال‌تر و جذاب‌تر** شود، **انیمیشن‌ها و جزئیات ظریف بیشتری** اضافه شود، و **دایره خط‌دار آبی‌رنگی که هنگام کشیدن (drag) دور ناب‌ها ظاهر می‌شد حذف گردد**.
  - **Pass 3 / v3 (نسخه فعلی — مینیمال لوکس + انیمیشن‌های `60 Hz` + حذف کامل دایره آبی دور ناب):**
    - کد: **`82dd4bc`** (`82dd4bc41d37f00afaea5f84a4ed3b8766151ef1`) — `12` فایل در `src/ui/` و `src/plugin/PluginEditor.{h,cpp}` بدون تغییر در DSP/State/CMake.
- **CI نهایی v3 (Windows MSVC x64):** Run **[`#47864040183`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47864040183)** (**در اولین اجرا `success`** در `6m16s`، Job `146785460268`).
- **آرتیفکت VST3:** **`RiseIt-Windows-x64-VST3`** — ID: **`16080071573`** (`4,617,858` بایت ≈ `4.40 MiB`، `/MT`).
- **دانلود مستقیم آرتیفکت v3:** `https://github.com/Suushian/Rise-it-Plugin/actions/runs/47864040183/artifacts/16080071573`
- **وضعیت کلی:** **`PARTIAL`** *(تمامی بررسی‌های خودکار روی Windows MSVC x64 در اولین اجرا `PASS` شدند: `doctest` **`34/34`** / **`11,151/11,151`** assertion، بنچمارک **`16/16`**، ماتریس **`30/30 PASS`** و **`pluginval v1.0.4` سطح ۵**؛ در انتظار **بررسی بصری v3، تأیید حذف دایره آبی حین drag ناب‌ها، تست انیمیشن‌ها و مقیاس DPI (`100%–200%`) در FL Studio 26 روی Windows 11 x64** توسط کاربر).*

> **تغییرناپذیری DSP و State:** فرمت `RSIT` v1 (FLAC + JSON `schemaVersion = 2`)، هسته `riseit_dsp`، `CMakeLists.txt` (`57` فایل `src/` + `5` فایل `tests/`) و پالت `PaletteTokens.h` در v3 کاملاً دست‌نخورده باقی ماندند.

## محیط تست
- **Linux (Static Audit / پیش‌تر Unit Tests GCC):** Debian 12 x86_64، `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror -pthread` — `33/33` روی `d9ea812`؛ فایل‌های DSP/common/tests در v3 تغییر نکردند).
- **Windows CI Build (v3):** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`، Release)، Run [`#47864040183`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47864040183).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6` (`654bdbc7`)، `signalsmith-stretch 1.4.0` (`a670068d`)، `signalsmith-linear 0.6.4` (`de55e6a5`)، `doctest v2.5.3` (`2d0a9359`).
- **سیستم هدف کاربر (در انتظار تأیید نهایی):** Windows 11 x64 + FL Studio 26.

## تغییرات کلیدی در Phase 4 v3 (`82dd4bc`)

### ۱. حذف کامل دایره خط‌دار آبی دور ناب هنگام Drag (و رفتار تمیز `:focus-visible`)
- خط دور (stroked focus circle) در `RiseItLookAndFeel::drawRotarySlider` (`src/ui/Theme.h`) **به‌طور دائمی حذف شد** و تمام خطوط فوکوس خشن روی دکمه‌ها و کمبوباکس‌ها نیز با هاله نرم `drawSoftGlowRect` جایگزین شدند.
- در **۳۳ کنترل ماوسی** (`MacroKnob`, `IntensityCapsule`, `BacklitSegmentBar`, `WaveformView`, `ExternalDragButton`, `AnimatedActionButton`, `VectorIconButton`, `PresetPillButton`, `ChevronToggleButton`, `PresetBrowserOverlay`, `SettingsOverlay` و دکمه‌ها/اسلایدرهای `PluginEditor`) متد `setMouseClickGrabsKeyboardFocus(false)` فعال شد تا کلیک یا کشیدن ماوس هیچ حلقه فوکوس مزاحمی ایجاد نکند؛ در عین حال ناوبری با کلید **`Tab`** همچنان هاله نرم و دسترس‌پذیر (کیبوردی) نمایش می‌دهد.
- هنگام کشیدن هر ناب، به‌جای دایره مزاحم، **کپسول عدد زیر ناب (value pill)** با پس‌زمینه مات فیروزه‌ای و درخشش ملایم بالا می‌آید (`dragAnim_`) و حس لمسی دقیق و مدرن منتقل می‌کند.

### ۲. مینیمالیسم مدرن و ظرافت در کوچک‌ترین جزئیات بصری
- **حذف خطوط `+` متقاطع داخلی** از عرشه `2 × 3` ناب‌ها تا ۶ ناب آلومینیومی تراش‌خورده با سایه ۴-لایه و فضای منفی شیشه‌ای نفس بکشند.
- **لبه بازتاب نور ظریف (`drawSpecularTopEdge`)** و حاشیه‌های نازک `0.85 px` روی کارت‌های شیشه‌ای عرشه کنترل، اسیلوسکوپ، کشوی `Advanced` و overlayها.
- **ناب‌های ارتقایافته (`Theme.h`):** سطح بالایی مقعر (concave dish)، سایه ۴-لایه نرم، رینگ **۲۹-نقطه‌ای LED** با جرقه درخشان روی نقطه پایانی (leading spark)، ناب قهرمان `INTENSITY` با **مقیاس ۳۳-نقطه‌ای**، حذف برچسب اضافه `"SWEEP %"`، نماد **`%` بالانویس (superscript)** در نمایشگر ۷-سگمنت LED، و اسلایدرهای خطی با مهره دایره‌ای مدرن.
- **ساعت خروجی بدون قاب (frameless floating clock):** حذف باکس تیره دور ساعت در ردیف `BARS / BATCH` برای تایپوگرافی تمیز (`00:07.50` فیروزه‌ای کنار `4 bars @ 128.0` محو).
- **نوار ابزاری مینیمال + برچسب‌های زنده Preset DNA:** خط شلوغ راهنمای میانبرهای کیبورد از نمای اصلی حذف شد و به‌صورت **چیپ‌های زنده Preset DNA (`drawTagChip`)** (`STRETCH`, `+12 ST`, `FILT 50%`, `STUT 1/64`, `SPACE 40%`, `CUT`/`RING`) نمایش داده می‌شود؛ راهنمای میانبرها با **بج‌های کلید (`drawKeycapBadge`)** تمیز به داخل پنجره `Settings` منتقل شد.
- **نشانگر تغییر preset مینیمال:** جایگزینی `*` متنی با یک نقطه LED فیروزه‌ای درخشان در `PresetPillButton`.
- **نوار وضعیت شیشه‌ای تیره:** حذف باکس اضافه دور برچسب وضعیت و استفاده از جداکننده عمودی باریک به‌همراه LED تنفسی.

### ۳. انیمیشن‌های غنی‌تر `60 Hz` (با بازرسم انتخابی کم‌مصرف)
| بخش | انیمیشن جدید در v3 |
|-----|-------------------|
| **`MacroKnob` & `IntensityCapsule`** | هاله موجی حلقوی (`rippleAnim_`) هنگام Reset با دابل‌کلیک یا پرش بزرگ Preset؛ فشردگی ظریف لمسی (`dragAnim_`) روی Big Knob؛ درخشش پویا در پس‌زمینه LED ۷-سگمنت متناسب با مقدار `Intensity`؛ بالا آمدن نرم value pill حین drag. |
| **`BacklitSegmentBar`** | فیزیک کشیدگی سرعتی (`animVelStretch_`) حین لغزش بلوک نورانی + نور موضعی تعقیب‌کننده ماوس (`hoverSpotIdx_`/`hoverSpotAlpha_`). |
| **`WaveformView`** | آیکون اکولایزر موجی متحرک در حالت `Empty` (بازرسم محدود به زیرمستطیل کوچک آیکون)؛ **براکت‌های گوشه‌ای (L-brackets) تپنده** و کادر نقطه‌چین درخشان هنگام کشیدن فایل صوتی روی پلاگین؛ افکت شکوفایی ورود (`sourceRevealAnim_`) پس از بارگذاری سمپل جدید؛ **مورف نرم دو منحنی `Pitch` و `Filter`** هماهنگ با حرکت ناب‌ها؛ درخشش موضعی میله‌های موج نزدیک خط `playhead`؛ لجند مینیمال نقطه‌های درخشان (`● Pitch` / `● Filter`) و محوشدن نرم برچسب‌های زمانی Start/End. |
| **`AnimatedActionButton` (`Preview` و `Render`)** | دکمه‌های جدید با آیکون‌های برداری خالص (`drawPlayStopIcon`، `drawRenderSparkIcon`، `drawCloseIcon`)، هاله hover نرم، عمق فشار لمسی (`pressAnim_`)، و **درخشش شیشه‌ای مورب دوره‌ای (`drawDiagonalSheen`)** در حالت `Loaded` و `Stale` برای هدایت طبیعی چشم به `Render`. |
| **`ExternalDragButton`** | موج نور مورب شیشه‌ای در لحظه آماده شدن (`Ready`) و هر `~4.4 s` + عمق فشار لمسی (`pressAnim_`) + حرکت کوچک فلش راست روی hover. |
| **`MiniVuMeter`** | **دنباله فسفری (phosphor trail)** پشت عقربه آنالوگ، دو نردبان میکرو-LED هشت‌بخشی `L/R` و انعکاس شیشه‌ای مورب روی صفحه متر. |
| **هدر (`PresetPillButton`, `VectorIconButton`, `ChevronToggleButton`)** | **انیمیشن slide-fade جهتی نام preset** هنگام کلیک روی `[<]` / `[>]`؛ **چرخش نرم چرخ‌دنده `Settings`** (`18°` روی hover و `45°` هنگام باز شدن پنل)؛ تغییرشکل نرم فلش `Advanced` بین بالا و پایین. |
| **`PresetBrowserOverlay`** | **نوارهای انتخاب لغزان (gliding highlights)** در هر ۳ ستون (`CATEGORY`, `STYLE`, `PRESETS`)، انیمیشن جهش کشسان ستاره علاقه‌مندی (`starPopAnim_`) هنگام کلیک، چیپ‌های DNA در فوتر و اسکرول‌بار گرد باریک اختصاصی. |
| **نوار وضعیت (Status Bar)** | **نقطه LED تنفسی (breathing LED dot)** با بازرسم محدود به زیرمستطیل کوچک `24 × 26 px` (تندتر در `Rendering`، آرام در `Ready`/`Loaded`). |

## تضمین کنتراست WCAG 2.1 AA+/AAA (`src/common/PaletteTokens.h` — بدون تغییر در v3)
همه ۴ لایه سطحی (`kWell #090c14`، `kBg #0f121c`، `kSurface #151926`، `kSurfaceAlt #1c2233`) و ۱۰ رنگ پیش‌زمینه در `tests/test_phase4.cpp` به‌صورت خودکار تست می‌شوند:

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

- **متن تیره روی کلیدهای نورانی (`kTextOnAccent #05111d`):** روی `kAccent` برابر **`9.76:1`**، روی `kAccentText` برابر **`12.85:1`** و روی `kOk` برابر **`9.89:1`** — همگی **WCAG AAA**.

## میانبرهای کیبورد (نمایش‌داده‌شده با Keycap Badge داخل `Settings`)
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

## نتایج ممیزی استاتیک و Windows CI (v3 — کامیت `82dd4bc`)
- **ممیزی استاتیک پیش از push:**
  - `57` فایل `src/` و `5` فایل `tests/` همگی در `CMakeLists.txt` ثبت شده‌اند (`missing = 0`).
  - **`0` بایت غیر-ASCII** در `src/plugin/` و `src/ui/` (`AD-11` — یک em-dash در کامنت `Theme.h:1209` پیش از commit به `-` تبدیل شد).
  - توازن کامل `{ } ( ) [ ]` (`unbalanced = 0`)؛ **`0` نشت نام کاربری ویندوز**؛ `0` فراخوانی منسوخ `Font::getStringWidth`؛ `0` باگ `ColourGradient::addColour(1.0, ...)`.
  - ترتیب اعضای `PluginEditor.h` تأیید شد (`last juce::Slider` خط `302`، `sliderMenus_` خط `324`) و `setResizable` / `setResizeLimits` / `setSize` در آخرین خطوط constructor (`PluginEditor.cpp:1386–1388`).
  - تأیید API `juce::TextLayout::getStringWidth` در `JUCE 9.0.6` (`654bdbc7`).
- **Windows MSVC x64 CI — Run [`#47864040183`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47864040183) (اولین اجرا **`success`** در `6m16s`، Job `146785460268`):**
  - `Build VST3, Unit Tests, and Benchmark (Release)`: **`PASS`** (صفر خطا).
  - `doctest`: **`34/34`** test case، **`11,151/11,151`** assertion — **`PASS`**.
  - `riseit_bench` (`16/16` کامل و بدون برش): **`PASS`**
    - `1s | 4 bar @ 128 Stretch`: `228.5 ms` (`32.8x RT`) | `Tape`: `132.9 ms` (`56.4x RT`)
    - `60s | 16 bar @ 70 Stretch`: `1678.5 ms` (`32.7x RT`) | `Tape`: `981.5 ms` (`55.9x RT`)
    - `4s hot | limit`: `238.9 ms` (`31.4x RT`, `-1.06 dBTP`)
    - `Preset: Vocal Lift` (`9.30 s`): **`356.6 ms` (`26.1x RT`)**
    - `Preset: Drum Roll 1/64` (`5.52 s`): **`283.1 ms` (`19.5x RT`)**
    - `Preset: Air Wash Ring` (`17.98 s`): **`849.0 ms` (`21.2x RT`)**
    - `Preset: Hyper Tape +24` (`6.40 s`): **`333.9 ms` (`19.2x RT`)**
    - `Peak process RSS`: **`115.2 MB`** (`NFR-07 < 300 MB`)
  - `riseit_bench.exe --matrix`: **`30/30 PASS`** (`Peak RSS: 26.5 MB`).
  - `pluginval v1.0.4` سطح ۵ (شامل `Editor`، `Audio processing`، `Plugin state`، `Automation`، `Editor Automation`، `vst3 validator` و Bus layout): **`SUCCESS`**.
  - آرتیفکت **`RiseIt-Windows-x64-VST3`**: ID **`16080071573`** (`4,617,858` بایت ≈ `4.40 MiB`، `/MT`).

## چک‌لیست تست دستی کاربر در FL Studio 26 (Windows 11 x64)
1. **نصب:** دانلود و استخراج آرتیفکت **`16080071573`** و جایگزینی `RiseIt.vst3`.
2. **حذف دایره آبی دور ناب‌ها:** کلیک و کشیدن عمودی/افقی روی تک‌تک ناب‌های `2×3` و `INTENSITY` — نباید هیچ دایره خط‌دار آبی ظاهر شود؛ به‌جای آن کپسول عدد زیر ناب نرم روشن می‌شود. (دابل‌کلیک برای مشاهده موج حلقوی `ripple` ریست).
3. **مینیمالیسم و وضوح:** بررسی نبود خطوط `+` داخل عرشه `2×3`، لبه نورانی ظریف کارت‌ها، ساعت خروجی بدون قاب، چیپ‌های زنده `Preset DNA` در نوار پایین عرشه، و بج‌های کیبورد (`keycaps`) داخل `Settings`.
4. **انیمیشن‌های جدید (`60 Hz`):**
   - حالت `Empty`: اکولایزر موجی آرام + کشیدن فایل صوتی روی پنجره (مشاهده براکت‌های گوشه‌ای تپنده) و bloom ورود موج پس از رها کردن.
   - تغییر preset با `[<]` / `[>]`: انیمیشن slide-fade نام preset، حرکت موتورایز ناب‌ها + موج ripple + مورف نرم دو منحنی `Pitch`/`Filter`.
   - دکمه‌های `Preview` و `Render` (موج نور مورب در `Loaded`/`Stale`) و `Drag WAV to Playlist` (در `Ready`).
   - چرخ‌دنده `Settings` (چرخش `45°` هنگام باز شدن) و مرورگر ۳-ستونه (`P`: نوار انتخاب لغزان در هر ۳ ستون + جهش ستاره علاقه‌مندی).
   - `MiniVuMeter` هنگام پخش `Preview` (دنباله فسفری عقربه + نردبان‌های ۸-بخشی `L/R`) و نقطه LED تنفسی در نوار وضعیت.
5. **مقیاس DPI و `AD-12`:** تست `100% / 125% / 150% / 200%`، ناوبری `Tab` با کیبورد (هاله نرم فوکوس)، و قفل بودن `Drag` در حالت `Stale`.

## محدودیت‌های شناخته‌شده و مرحله بعد
- وضعیت فاز ۴ تا زمان **تأیید نهایی شما در FL Studio 26** به‌صورت **`PARTIAL`** باقی می‌ماند؛ ادغام (merge) فاز ۴ یا شروع **فاز ۵** تنها پس از تأیید صریح شما انجام خواهد شد.
- به دلیل headless بودن محیط CI، ثبت اسکرین‌شات واقعی از FL Studio 26 تنها روی سیستم شما امکان‌پذیر است.
