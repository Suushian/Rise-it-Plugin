# Phase 4 Report — RiseIt (v4.3 Final — Orbital UI, VBlank, 112 Presets & Unified Glass Theme)

## خلاصه
- **فاز:** فاز ۴ — بازطراحی و صیقل UI/UX پرچم‌دار (`docs/05-roadmap.md` و `docs/04-ux-spec.md`)
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin` (ادغام‌شده به `main` از طریق Pull Request #6)
- **تاریخچه نسخه‌های فاز ۴:**
  - **Pass 1 (تأیید عملکردی):** کد `95b334e` | گزارش `59232b4` | CI `#47841533105` (`success` در `5m32s`، آرتیفکت `16070071369`). تأیید صحت عملکرد در FL Studio 26 و درخواست بازطراحی بصری سخت‌افزاری.
  - **Pass 2 / v2 (بازطراحی پرچم‌دار):** کد `15b5166` (پس از `d9ea812`, `0e3ac30`) | گزارش `3f79dc5` | CI `#47856821793` (`success` در `5m44s`، آرتیفکت `16075483300`). درخواست مدرن‌تر و مینیمال‌تر شدن، انیمیشن‌های بیشتر و حذف دایره آبی حین drag ناب‌ها.
  - **Pass 3 / v3 (صیقل مینیمال + انیمیشن `60 Hz`):** کد `82dd4bc` | گزارش `be38008` | CI `#47864040183` (`success` در `6m16s`، آرتیفکت `16080071573`). درخواست کاربر برای **تغییر کامل چیدمان به طراحی خلوت و بی‌شلوغی** («فایل را بیندازی، با چند ناب بازی کنی، یک دکمه بزنی و رایز عالی بگیری»)، رفع ایرادات UI/UX و **استفاده از فونت زیباتر و متمایز**.
  - **Pass 4 / v4 (چیدمان مداری تک‌مسیره `Center-Stage One-Flow` + فونت‌های داخلی):** کد `f02cb29` | گزارش `d78958f` | CI `#47871080316` (`success` در `4m52s`، آرتیفکت `16081873858`). کاربر طراحی، چیدمان و فونت را پسندید و درخواست کرد **بدون حذف یا اضافه کردن هیچ عنصری، انیمیشن‌ها واقعاً `60 Hz`، نرم و روان شوند**.
  - **Pass 5 / v4.1 (همگام‌سازی سخت‌افزاری `VBlank` + روان‌سازی کامل انیمیشن‌ها):** کد `eb2d907` | گزارش `c944fa7` | CI `#47878158302` (`success` در `6m20s`، آرتیفکت `16086069392`). با رضایت کامل کاربر تأیید شد و درخواست افزودن **۱۰۰ پریست آماده استفاده خاص و متفاوت** ثبت گردید.
  - **Pass 6 / v4.2 (افزودن ۱۰۰ پریست کارخانه‌ای منحصربه‌فرد؛ مجموع ۱۱۲ پریست):** کد `3a8a42f` | گزارش `bb38f93` | CI `#47884858264` (`success` در `7m43s`، آرتیفکت `16090260637`).
  - **Pass 7 / v4.3 (نسخه نهایی — یکپارچه‌سازی کامل Tooltipهای هاور، منوهای پاپ‌آپ/ورودی‌ها و پنجره `Settings` با تم اصلی):**
    - کد: **`246cfb6`** (`246cfb6b1136e82c21c8b80722bc1af4c2a39694`) — `6` فایل (`src/ui/Theme.h`، `src/ui/HardwareWidgets.cpp`، `src/ui/SettingsOverlay.{h,cpp}`، `src/plugin/PluginEditor.{h,cpp}`؛ `+613/-136`).
- **CI نهایی v4.3 (Windows MSVC x64):** Run **[`#47889114524`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47889114524)** (**در اولین اجرا `success`** در `6m41s`، Job `146874192393`).
- **آرتیفکت VST3 نهایی فاز ۴:** **`RiseIt-Windows-x64-VST3`** — ID: **`16091179614`** (`4,953,176` بایت ≈ `4.72 MiB`، `/MT`).
- **دانلود مستقیم آرتیفکت نهایی فاز ۴ (v4.3):** `https://github.com/Suushian/Rise-it-Plugin/actions/runs/47889114524/artifacts/16091179614`
- **وضعیت کلی:** **`PASS`** *(تمامی بررسی‌های خودکار روی Windows MSVC x64 با موفقیت پاس شدند — `doctest` **`35/35`** / **`14,705/14,705`** assertion، تست رندر کامل **`112/112`** پریست، بنچمارک **`16/16`** با `Peak RSS: 115.4 MB`، ماتریس **`30/30 PASS`** و **`pluginval v1.0.4` سطح ۵** — و **کاربر در FL Studio 26 روی Windows 11 x64 نسخه نهایی را تأیید کرد**: «الان عالیه»).*

> **تغییرناپذیری DSP و State:** فرمت `RSIT` v1 (FLAC + JSON `schemaVersion = 2`)، الگوریتم‌های هسته `riseit_dsp`، ۱۲ پریست کلاسیک اولیه (`#001..#012`)، `PluginProcessor`، تعداد پارامترهای میزبان (`0`) و پالت `PaletteTokens.h` (WCAG 2.1 AA+/AAA) کاملاً سازگار با نسخه‌های قبل حفظ شدند.

## محیط تست
- **Windows CI Build (نهایی v4.3):** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`، Release)، Run [`#47889114524`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47889114524).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6` (`654bdbc7`)، `signalsmith-stretch 1.4.0` (`a670068d`)، `signalsmith-linear 0.6.4` (`de55e6a5`)، `doctest v2.5.3` (`2d0a9359`).
- **فونت‌های داخلی جدید (`assets/fonts/`، مجوز `SIL OFL 1.1`):**
  - `SpaceGroteskRegular.ttf` (`114,428` B)
  - `SpaceGroteskMedium.ttf` (`116,664` B)
  - `SpaceGroteskBold.ttf` (`116,056` B)
  - `JetBrainsMonoMedium.ttf` (`270,316` B)
  - فایل‌های مجوز: `OFL-SpaceGrotesk.txt` و `OFL-JetBrainsMono.txt` (جمع کل پوشه `626,358` بایت ≈ `611.7 KiB`).
- **سیستم هدف کاربر (در انتظار تأیید نهایی):** Windows 11 x64 + FL Studio 26.

## تغییرات کلیدی در Phase 4 v4 (`f02cb29`)

### ۱. تایپوگرافی متمایز و حرفه‌ای (Embedded Fonts با `juce_add_binary_data`)
- به‌جای فونت پیش‌فرض سیستم ویندوز، دو خانواده فونت هماهنگ و ویژه ابزارهای صوتی مدرن مستقیماً درون باینری VST3 (`RiseItAssets` / `RiseItAssets.h`) تعبیه شدند:
  - **`Space Grotesk` (`Regular` / `Medium` / `Bold`):** فونت هندسی معاصر با شخصیت بوتیک برای لوگو (`RISEIT`)، نام presetها، برچسب‌های tracked uppercase، عناوین دکمه‌ها و overlayها.
  - **`JetBrains Mono` (`Medium`):** اعداد هم‌عرض (tabular) بدون لرزش افقی برای درصد بزرگ مرکزی `INTENSITY`، ساعت خروجی (`00:07.50`)، مقادیر ناب‌ها (`+12 st`, `50%`)، اعداد `BARS`، `BPM`، کدهای شماره‌گذاری preset و برچسب‌های زمانی Waveform.
- مدیریت بارگذاری از طریق `juce::SharedResourcePointer<FontBundle>` داخل `RiseItLookAndFeel` (`src/ui/Theme.h`): فونت‌ها **فقط یک بار** در طول عمر editor پارس می‌شوند و با بسته شدن آخرین پنجره editor به‌طور خودکار آزاد می‌گردند (**صفر هشدار leak در `pluginval`**).
- مسیر `"assets/**"` به فیلترهای `push.paths` و `pull_request.paths` در `.github/workflows/windows-build.yml` اضافه شد.

### ۲. چیدمان جدید «مداری تک‌مسیره» (`Center-Stage One-Flow` — `860 × 560` بسته / `860 × 724` باز)
تمامی باکس‌های تودرتو، خطوط متقاطع، نمایشگرهای تکراری و شلوغی دکمه‌ها حذف شدند تا چشم کاربر به‌صورت طبیعی از بالا به پایین در **۳ گام** حرکت کند (**Drop → Tweak → Render / Drag**):

1. **هدر تک‌خطی هوا‌دار (`48 px`):** لوگوی **`RISEIT`** | کپسول شناور **`‹ Preset ▾ ›`** (با نقطه فیروزه‌ای درخشان برای حالت تغییریافته و انیمیشن slide-fade) | **`BPM`** + **`SYNC`** + چرخ‌دنده **`Settings`** (تگ نسخه `RiseIt v0.1.0` به هدر داخلی `Settings` منتقل شد).
2. **صحنه عریض Waveform / Drop-Zone (`~115 px`):** در حالت `Empty` یک بوم آرام با آیکون اکولایزر موجی زنده است که کلیک روی هر نقطه آن `Browse` را باز می‌کند (دکمه‌های `Replace` و `×` **فقط پس از بارگذاری سمپل** به‌صورت شناور نمایش داده می‌شوند). نوار متادیتای شلوغ به **`• filename.wav  3.20s`** خلاصه شد و مشخصات کامل (`Hz / ch / bit`) به tooltip منتقل گردید.
3. **خط زمان‌بندی آرام (`29 px`):** فقط **`BARS`** (`1  2  4  8  16` با کپسول لغزان) در کنار ساعت بدون قاب **`00:07.50`** با فونت `JetBrains Mono`. *(گزینه `Batch 1x|3x|5x` مطابق `docs/04-ux-spec.md` به کشوی `More` / `Advanced` منتقل شد و وقتی `> 1x` باشد یک نشانگر ظریف `3x`/`5x` کنار دکمه `More` دیده می‌شود.)*
4. **صحنه مداری یکپارچه (`~217 px` — بدون هیچ کادر اضافی):**
   - **گوی قهرمان مرکزی `HeroIntensityOrb` (`211 × 211 px` پیش‌فرض):** جایگزین `IntensityCapsule` و `MiniVuMeter` جداگانه شد؛ **هاله صوتی استریوی زنده `L/R`** (متر هماهنگ با `PreviewPlayer`) به‌صورت هم‌مرکز پیرامون حلقه بیرونی آن می‌درخشد، همراه با تاج دقیق ۴۱-تیک، قوس قدرت `270°` نورانی و نمایشگر بزرگ `%` با `JetBrains Mono` روی کلاهک مقعر شیشه‌ای.
   - **بال چپ (Tone & Motion):** `PITCH` (بالا)، `STUTTER` (میانی بیرونی)، `FILTER` (پایین — با رنگ مرجانی هماهنگ با منحنی فیلتر داخل Waveform).
   - **بال راست (Space & Output):** `SPACE` (بالا)، `WIDTH` (میانی بیرونی)، `LEVEL` (پایین).
   - **خطوط مسیریابی سیگنال (constellation arcs):** کمان‌های بسیار ظریفی که گوی مرکزی `INTENSITY` را به ۶ ناب پیرامونی متصل می‌کنند و هنگام hover/drag روی `INTENSITY` یا هر ناب، نرم روشن می‌شوند (نمایش بصریِ کنترل‌هایی که توسط `Intensity` مقیاس می‌گیرند).
5. **ردیف سوییچ‌های کم‌صدا (`28 px` — سبک `SubtleGlass`):** `Stretch | Tape` · `Cut | Ring` *(در حالت `Ring` کپسول کوچک `1.5s` بدون تکان دادن هیچ نابی کنارش ظاهر می‌شود)* · `Off | White | Pink` · دکمه **`More ▾`**. ردیف تکراری ۷ چیپ DNA از صفحه اصلی حذف شد (همچنان داخل `Preset Browser` موجود است).
6. **نوار اقدام تک‌دکمه‌ای تغییرشکل‌دهنده (`48 px` — Morphing Primary CTA):**
   - **`Empty`:** `[ Preview ]` *(غیرفعال)* | **`[ Render Riser ]`** *(غیرفعال، راهنمای «Drop a sample above to start»)* | `[ 📁 ]`.
   - **`Loaded`:** `[ Preview Source ]` | دکمه قهرمان فیروزه‌ای **`[ ✦ Render Riser ]`** *(با درخشش شیشه‌ای مورب و زیرنویس مدت‌زمان)* | `[ 📁 ]`.
   - **`Rendering`:** `[ Preview ]` *(غیرفعال)* | **`[ × Cancel Render ]`** با **نوار پیشرفت زنده داخلی (`setProgressFill`)** و درصد لحظه‌ای | `[ 📁 ]`.
   - **`Ready`:** `[ Preview Riser ]` + `[ Src ]` (تست A/B) | کارت قهرمان **`[ Drag WAV to Playlist → ]`** *(یا `Drag All 3/5 WAVs` در Batch)* | دکمه فشرده **`[ ↻ ]`** (`Re-Render` با چرخش روی hover) | `[ 📁 ]`.
   - **`Stale`:** `[ Preview Source ]` | دکمه قهرمان کهربایی **`[ ↻ Re-Render Riser ]`** *(زیرنویس «Settings changed - drag locked until updated»؛ `dragOutBtn_` مطابق **`AD-12`** کاملاً مخفی و غیرفعال می‌شود)* | `[ 📁 ]`.
   - **`Error`:** دکمه قرمز حاشیه‌دار **`[ Retry Render ]`** / **`[ Browse Audio... ]`** برای بازیابی فوری بدون modal مزاحم.
7. **نوار وضعیت تک‌خطی آرام (`24 px`):** نقطه LED تنفسی + وضعیت + توضیح کوتاه (فقط زیرمستطیل LED بازرسم می‌شود).

### ۳. رفع ایرادات UI/UX و بهبود ناب‌ها
- **ناب‌های مدرن‌تر (`Theme.h`):** جایگزینی نقطه‌های پراکنده v3 با **قوس نورانی پیوسته و روان** (پشتیبانی کامل از حالت دوقطبی برای `PITCH` و رنگ سفارشی مرجانی برای `FILTER`)، کلاهک مقعر ابسیدین، **صفر دایره خط‌دار آبی هنگام drag** (`32` محافظ `setMouseClickGrabsKeyboardFocus(false)` + هاله نرم فقط برای فوکوس کیبوردی `Tab`).
- **تضمین عدم تداخل هندسی در تمام اندازه‌ها:** بررسی ریاضی دقیق `resized()` از `780 × 516` (حداقل عرض/ارتفاع، حتی همراه با نوار `Batch` و کشوی `More`) تا `860 × 724` (`vertM >= +2 px`، `orbD = 154..213 px`، `knobH = 74..102 px`).
- **بودجه سطح اول مطابق `docs/04-ux-spec.md`:** دقیقاً `7` ماکرو (`INTENSITY` + ۶ ناب مداری) + `4` سوییچ فشرده (`Bars`, `Mode`, `End`, `Noise`) در صفحه اصلی؛ تمامی تنظیمات پیشرفته (منحنی، HP/LP، Stutter Rate/Source، Space/Delay، **`Batch 1x|3x|5x`** و `Seed`) در کشوی ۳-ردیفه `More ▾` (`A`).

## تضمین کنتراست WCAG 2.1 AA+/AAA (`src/common/PaletteTokens.h` — بدون تغییر)
همه ۴ لایه سطحی (`kWell #090c14`، `kBg #0f121c`، `kSurface #151926`، `kSurfaceAlt #1c2233`) و ۱۰ رنگ پیش‌زمینه در `tests/test_phase4.cpp` به‌صورت خودکار تست می‌شوند (`>= 5.05:1` روی تمامی سطوح؛ `kTextOnAccent #05111d` روی `kAccent`/`kAccentText`/`kOk` برابر `9.76` / `12.85` / `9.89:1` — **WCAG AAA**).

## نتایج ممیزی استاتیک و Windows CI (v4 — کامیت `f02cb29`)
- **ممیزی استاتیک پیش از push:**
  - `57` فایل `src/`، `5` فایل `tests/` و `4` فایل فونت `.ttf` همگی در `CMakeLists.txt` ثبت شده‌اند (`missing = 0`).
  - هدر باینری هر ۴ فونت TTF (`00010000`) و تطابق دقیق نمادهای `RiseItAssets::*_ttf` و `*_ttfSize` تأیید شد.
  - **`0` بایت غیر-ASCII** در `src/plugin/` و `src/ui/` (`AD-11`).
  - توازن کامل `{ } ( ) [ ]` (`unbalanced = 0`)؛ **`0` نشت نام کاربری ویندوز**؛ `0` نماد باقی‌مانده از v3 (`IntensityCapsule`, `MiniVuMeter`, `kKnobStyleProp`, توابع 7-segment)؛ `0` فراخوانی منسوخ `Font::getStringWidth`.
  - ترتیب سازنده و تخریب: `last juce::Slider` خط `315` پیش از `sliderMenus_` خط `335`؛ `setResizable` / `setResizeLimits` / `setSize` در آخرین خطوط constructor (`PluginEditor.cpp:1397–1399`).
  - **`32` کنترل** دارای `setMouseClickGrabsKeyboardFocus(false)`؛ صفر حلقه فوکوس خط‌دار در `drawRotarySlider`.
- **Windows MSVC x64 CI — Run [`#47871080316`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47871080316) (اولین اجرا **`success`** در `4m52s`، Job `146810409912`):**
  - `Configure CMake` + `Build VST3, Unit Tests, and Benchmark (Release)` (شامل `RiseItAssets`): **`PASS`** (صفر خطا و صفر هشدار کد).
  - `doctest`: **`34/34`** test case، **`11,151/11,151`** assertion — **`PASS`**.
  - `riseit_bench` (`16/16` کامل و بدون برش): **`PASS`**
    - `1s | 4 bar @ 128 Stretch`: `183.9 ms` (`40.8x RT`) | `Tape`: `109.1 ms` (`68.7x RT`)
    - `60s | 16 bar @ 70 Stretch`: `1364.4 ms` (`40.2x RT`) | `Tape`: `805.3 ms` (`68.1x RT`)
    - `4s hot | limit`: `190.5 ms` (`39.4x RT`, `-1.06 dBTP`)
    - `Preset: Vocal Lift` (`9.30 s`): **`282.5 ms` (`32.9x RT`)**
    - `Preset: Drum Roll 1/64` (`5.52 s`): **`217.8 ms` (`25.3x RT`)**
    - `Preset: Air Wash Ring` (`17.98 s`): **`670.3 ms` (`26.8x RT`)**
    - `Preset: Hyper Tape +24` (`6.40 s`): **`264.5 ms` (`24.2x RT`)**
    - `Peak process RSS`: **`115.3 MB`** (`NFR-07 < 300 MB`)
  - `riseit_bench.exe --matrix`: **`30/30 PASS`** (`Peak RSS: 26.6 MB`).
  - `pluginval v1.0.4` سطح ۵ (شامل `Editor`، `Audio processing`، `Plugin state`، `Automation`، `Editor Automation`، `vst3 validator` و Bus layout): **`SUCCESS`**.
  - آرتیفکت **`RiseIt-Windows-x64-VST3`**: ID **`16081873858`** (`4,919,428` بایت ≈ `4.69 MiB`، `/MT`).

## بهینه‌سازی نرخ فریم و روانی انیمیشن‌ها در v4.1 (`eb2d907` — بدون حذف یا افزودن هیچ عنصر UI)
علت اصلی بریده‌بریده بودن (~`32 Hz`) در نسخه قبل این بود که `startTimerHz(60)` در JUCE معادل `startTimer(16 ms)` است؛ روی ویندوز با تیک `15.625 ms` هر تیک دوم از دست می‌رفت و علاوه بر آن خارج از فاز با `Direct2D` VSync مانیتور اجرا می‌شد. اصلاحات انجام‌شده:
- **همگام‌سازی واقعی با سخت‌افزار نمایشگر (`juce::VBlankAttachment`):** در `JUCE 9.0.6` روی ویندوز از `IDXGIOutput::WaitForVBlank()` استفاده می‌شود و `advanceAnimationFrame(timestampSec, true)` دقیقاً پیش از `Direct2D::handleDirect2DPaint()` روی **نرخ واقعی مانیتور (`60 / 120 / 144 / 165 / 240 Hz`)** اجرا می‌گردد. همراه با `Timer` پشتیبان هوشمند (`150 ms` در حالت فعال بودن VBlank یا پنجره مخفی؛ و `8 ms` — زیر تیک `15.625 ms` ویندوز برای `>= 64 Hz` — فقط اگر نمایشگر مجازی/headless فاقد DXGI VBlank باشد).
- **دقت `dt` زیرمیلی‌ثانیه‌ای:** حذف برش عددی `std::int64_t lastTickMs_` و جایگزینی با `double lastFrameSec_` (بازه `0.0005..0.05 s` برای پشتیبانی دقیق تا `360 Hz+`).
- **حذف پرش پله‌ای ناب‌ها هنگام Drag:** در `HeroIntensityOrb` و `MacroKnob` به‌جای چسباندن آنی قوس به اعداد صحیح (`PITCH` در `-24..+24` و `INTENSITY` در `0..100`)، قوس با سرعت بالا (`42.0`) به نرمی تعقیب می‌شود در حالی که عدد نمایش‌داده‌شده همچنان لحظه‌ای و دقیق است.
- **دسته‌بندی رسم موج (`RectangleList<float>` در `WaveformView`):** کاهش ~`1,140` دستور رسم مجزا در هر فریم به ~`5` دسته + چند میله اطراف `playhead` با ظاهر کاملاً یکسان.
- **میان‌یابی نرم `Playhead` در بافرهای بزرگ ASIO (`512/1024/2048`):** حرکت پیوسته خط پخش روی هر VBlank بین بلاک‌های ترد صوتی (با قفل ضد-انحراف).
- **کاهش شدید سربار بازرسم و قفل‌ها:** فعال‌سازی `setOpaque(true)` روی editor، بازرسم هدفمند فقط کادر کمانِ نابِ در حال تعامل (`repaintConstellationLink`) به‌جای بازرسم کل `stageRect_` و هر ۷ ناب، مسیر سریع lock-free برای `FontBundle` در `Theme.h` (حذف ~`120` قفل `SpinLock` در هر فریم)، جلوگیری از فراخوانی تکراری `resized()` در `PresetBrowserOverlay` / `SettingsOverlay`، اسکرول نرم با چرخ ماوس در مرورگر preset، متن شناور `float` بدون رند کردن پیکسلی در `PresetPillButton` و منحنی `easeOutCubic` + آستانه توقف ریز (`0.0002f`).

- **Windows MSVC x64 CI (v4.1 — کامیت `eb2d907`) — Run [`#47878158302`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47878158302) (`success` در `6m20s`، Job `146835344954`):**
  - `Build`: **`PASS`** (`0` خطا/هشدار کد) | `doctest`: **`34/34`** (`11,151/11,151`) | `riseit_bench`: **`16/16 PASS`** (`Peak RSS: 115.3 MB`؛ `Vocal Lift` `357.6 ms`) | `--matrix`: **`30/30 PASS`** (`Peak RSS: 26.6 MB`) | `pluginval v1.0.4` L5: **`SUCCESS`** | آرتیفکت: **`16086069392`** (`4,921,620` بایت ≈ `4.69 MiB`).

## بانک پریست‌های کارخانه‌ای در v4.2 (`3a8a42f` — ۱۲ کلاسیک + ۱۰۰ پریست جدید = ۱۱۲ پریست)
- **حفظ کامل سازگاری رو‌به‌عقب:** هر **۱۲ پریست اولیه** (`#001 Vocal Lift` تا `#012 Trap Chopper`) با همان ترتیب، نام و پارامترهای دقیق دست‌نخورده حفظ شدند تا پروژه‌های ذخیره‌شده، تست‌ها و بنچمارک‌ها کاملاً سازگار بمانند.
- **افزودن ۱۰۰ پریست طراحی‌شده و متمایز (`#013..#112`) در ۱۳ دسته‌بندی:**
  - `Vocal` (`10`)، `Synth` (`10`)، `Drums` (`10`)، `Tape` (`10`)، `Atmosphere` (`10`)، `Tension` (`10`)، `Bass` (`9`)، `Stereo` (`8`)، `Noise` (`8`)، `Trap` (`7`)، `Cinematic` (`7` — جدید)، `Downlifter` (`7` — جدید شامل ترمز نوار و فرودهای پس از دراپ)، `Utility` (`6`).
- **توزیع متعادل DSP در کل ۱۱۲ پریست:** `Stretch: 87` / `Tape: 25` | `Cut: 56` / `Ring: 56` (۵۰/۵۰ دقیق) | `Stutter: 40` (`Moving` و `Frozen` از `1/4` تا `1/64`) | `Noise: 69` (`White` و `Pink`) | `PitchUp: 101` / `PitchDown: 7` / `PitchFlat: 4`.
- **تضمین عددی یکتایی و تمایز:** `112/112` نام یکتا (بدون حساسیت به حروف)، `112/112` توضیح یکتا، `100%` ASCII (`AD-11`)، `112/112` pass کامل round-trip فایل JSON v2، و **حداقل فاصله اقلیدسی نرمال‌شده بین تمام `6,216` جفت پریست برابر `0.4300`** (بدون هیچ پریست تکراری یا شبیه‌به‌هم).
- **بهینه‌سازی مرورگر پریست (`PresetBrowserOverlay.cpp`) برای ۱۱۲+ مورد:**
  - افزودن **Viewport Row Culling** برای ستون دسته‌بندی‌ها و لیست پریست‌ها (فقط ~۱۲ ردیف قابل‌مشاهده در هر فریم رسم می‌شود تا نرخ فریم روی `144/240 Hz` قفل بماند).
  - رسم متن شناور `float` (`g.drawText`) برای اسکرول کاملاً نرم بدون لرزش پیکسلی و سرعت اسکرول متناسب با لیست `112`-تایی.
  - افزودن فیلتر استایل **`Pitch Fall`**، بهبود دقت **`Pitch Climb`** (`pitchEnd > pitchStart + 0.5`) برای تشخیص صحیح پریست‌هایی مثل `Vinyl Spin-Up` (`-12->0 ST`) و نمایش بازه کامل گام (مثلاً `-12->+12 ST`) در تگ پایین مرورگر.
- **راستی‌آزمایی محلی Linux (`g++ 12.2.0 -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror`):**
  - `doctest`: **`34/34`** (`14,703/14,703` assertion) | تست رندر واقعی هر **۱۱۲ پریست** با `signalsmith-stretch 1.4.0`: **`112/112 PASS`** (`maxTruePeak = -5.21 dBTP`، `minSamplePeak = -22.82 dBFS`، صفر `NaN/Inf`، صفر سکوت، شروع و پایان دقیقاً `0.0f`).
- **Windows MSVC x64 CI (v4.2 — کامیت `3a8a42f`) — Run [`#47884858264`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47884858264) (`success` در `7m43s`، Job `146859067628`):**
  - `Build`: **`PASS`** (`0` خطا/هشدار کد) | `doctest`: **`35/35`** (`14,705/14,705` assertion) | `riseit_bench`: **`16/16 PASS`** (`Peak RSS: 115.4 MB`؛ `Vocal Lift` `360.0 ms`) | `--matrix`: **`30/30 PASS`** (`Peak RSS: 26.7 MB`) | `pluginval v1.0.4` L5: **`SUCCESS`** | آرتیفکت: **`16090260637`** (`4,945,221` بایت ≈ `4.72 MiB`؛ تنها `+23.6 KB` افزایش حجم).

## یکپارچه‌سازی Tooltipها، پاپ‌آپ‌ها و منوی `Settings` در v4.3 (`246cfb6`)
- **Tooltipهای هاور هم‌تم با شیشه تیره اصلی (`RiseItLookAndFeel::drawTooltip` و `getTooltipBounds`):**
  - غیرفعال کردن `setOpaque(true)` پیش‌فرض `juce::TooltipWindow` روی Direct2D ویندوز (حذف کامل گوشه‌های سیاه مربعی اطراف کادر گرد).
  - کارت شیشه‌ای دودی `obsidian-sapphire` (`#141b2e → #090d17`) با سایه چندلایه نرم، هاله ملایم `cyan`، خط نور `specular` بالایی، نوار عمودی `cyan→indigo` در لبه چپ (هماهنگ با `PresetBrowserOverlay` و `PopupMenu`)، تایپوگرافی `Space Grotesk Medium` با چیدمان متوازن چندخطی (`createLayoutWithBalancedLineLengths`) و هایلایت خودکار میانبرها/راهنماهای داخل پرانتز به رنگ `accentText`.
  - جای‌گذاری هوشمند (جابه‌جایی خودکار به بالا/چپ در لبه‌های پنجره برای جلوگیری از پوشاندن دکمه‌ها) و **انیمیشن fade-in نرم قفل‌شده روی `VBlank`** در `PluginEditor::advanceAnimationFrame`.
- **یکپارچه‌سازی `PopupMenu` و `TextEditor` در کل پلاگین (`Theme.h`):**
  - پیاده‌سازی `drawPopupMenuBackground` با گرادیان شیشه‌ای تیره و کادر ظریف (حذف کادر سفید تیز `LookAndFeel_V3` در منوهای راست‌کلیک و دراپ‌داون‌ها).
  - پیاده‌سازی `fillTextEditorBackground` و `drawTextEditorOutline` با گوشه‌های گرد و هاله فوکوس `cyan` (اعمال خودکار روی مسیر Export در `Settings`، جستجو در مرورگر پریست و ویرایش عددی اسلایدرها).
- **بازطراحی هماهنگ منوی تنظیمات (`SettingsOverlay.{h,cpp}`):**
  - استفاده از دقیقاً همان گرادیان شاسی اصلی (`#111728 → #0f121c → #080b13`) با هاله ملایم `cyan` و قوس مداری محو پس‌زمینه.
  - نوار هدر شیشه‌ای با آیکون چرخ‌دنده داخل کاشی تیره، نشان نسخه `V0.1.0` و دکمه بستن آیکونی `×` با انیمیشن `VBlank` (رفع `gap` آیکون تک در `AnimatedActionButton` داخل `HardwareWidgets.cpp`).
  - دو کارت شیشه‌ای توکار: **۱)** `EXPORT FOLDER` با نمایشگر `JetBrains Mono` گرد، تگ `24-BIT PCM WAV` و دکمه‌های کپسولی `AnimatedActionButton` (`Browse...`, `Open Folder`, `Use Default`) + بنر هشدار کهربایی یکپارچه در صورت تشخیص OneDrive؛ **۲)** جایگزینی `ComboBox` قدیمی نرخ نمونه‌برداری با **`BacklitSegmentBar`** روان (`Follow DAW | 44.1 kHz | 48 kHz`) در کنار ردیف افقی **`UI SCALE`** (`100% | 125% | 150% | 200%`).
  - سینی میانبرهای صفحه‌کلید (`P`, `Space`, `Enter`, `A`, `1-5`, `Esc`) کاملاً وسط‌چین با محاسبه دقیق عرض (`measureKeycapBadgeWidth`) و فوتر با نشانگر LED زنده ذخیره خودکار + دکمه اصلی `Done` درخشان `cyan`.
- **Windows MSVC x64 CI (v4.3 — کامیت `246cfb6`) — Run [`#47889114524`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47889114524) (`success` در `6m41s`، Job `146874192393`):**
  - `Build`: **`PASS`** (`0` خطا/هشدار کد) | `doctest`: **`35/35`** (`14,705/14,705` assertion) | `riseit_bench`: **`16/16 PASS`** (`Peak RSS: 115.4 MB`؛ `Vocal Lift` `358.5 ms`) | `--matrix`: **`30/30 PASS`** (`Peak RSS: 26.7 MB`) | `pluginval v1.0.4` L5: **`SUCCESS`** | آرتیفکت: **`16091179614`** (`4,953,176` بایت ≈ `4.72 MiB`).

## بررسی نهایی (Final Audit) و چک‌لیست تأیید فاز ۴
- **ممیزی استاتیک کل کد در پایان فاز ۴:**
  - `AD-11` (ASCII خالص در کل `src/plugin/`، `src/ui/`، `PaletteTokens.h`، `PresetLibrary.{h,cpp}`، `test_phase3.cpp`، `test_phase4.cpp`): **`PASS`** (`20` فایل، `0` کاراکتر غیر-ASCII).
  - توازن کامل `{}` و `()` در کل codebase (`63` فایل `.h/.cpp`): **`PASS`**.
  - پوشش کامل `CMakeLists.txt` برای همه فایل‌های `.cpp` و ۴ فونت `assets/fonts/*.ttf` (`617,464` B + مجوزهای `SIL OFL 1.1`): **`PASS`** (`0` فایل یتیم).
  - خطوط دیباگ/موقت (`TODO/FIXME/HACK/DBG/printf/std::cout`) در diff فاز ۴: **`0`**.
  - ترتیب طول عمر و تخریب اعضای `PluginEditor` (`lookAndFeel_ < sliderMenus_ < vblankAttachment_ < tooltipWindow_` + پاک‌سازی صریح در destructor پیش از `setLookAndFeel(nullptr)`): **`PASS`**.
  - سازگاری ادغام با `origin/main` (`67d94fe`): **`0` تعارض (conflict)**.
- **چک‌لیست تست عملی کاربر در FL Studio 26 (Windows 11 x64) — همگی تأییدشده (`PASS`):**
  - [x] نصب و اجرای پایدار `RiseIt.vst3` (`16091179614`، `/MT`).
  - [x] تایپوگرافی داخلی `Space Grotesk` + اعداد هم‌عرض `JetBrains Mono` بدون لرزش.
  - [x] چیدمان مداری خلوت (`860 × 560` / بازشده `860 × 724`) و نبود دایره آبی مزاحم حین drag ناب‌ها.
  - [x] انیمیشن‌های روان همگام با `VBlank` سخت‌افزاری نمایشگر.
  - [x] جریان تک‌دکمه‌ای (`Render Riser` → `Drag WAV to Playlist →` → `Re-Render Riser` و قفل `AD-12`).
  - [x] مرورگر ۳ ستونه پریست (`P`) با **۱۱۲ پریست کارخانه‌ای** یکتا در ۱۳ دسته‌بندی + اسکرول روان (`row culling`).
  - [x] هم‌تم شدن کامل **Tooltipهای هاور**، منوهای `PopupMenu`، فیلدهای `TextEditor` و پنجره **`Settings`**.

## محدودیت‌های شناخته‌شده و مرحله بعد
- فاز ۴ با وضعیت **`PASS`** بسته و از طریق **PR #6** در `main` ادغام شد.
- چند کاراکتر `—` قدیمی در کامنت‌های فاز ۰/۱ (`src/common/` و `src/dsp/`، خارج از رشته‌های UI) وجود دارد که کامپایل `/utf-8` بدون هشدار آنها را می‌پذیرد و اثری روی رابط کاربری ندارد.
- هشدار غیرمسدودکننده GitHub Actions بابت deprecated شدن Node.js 20 در `actions/{checkout,cache,upload-artifact}@v4` بدون اثر روی خروجی است (در فاز ۵ قابل ارتقا به نسخه جدیدتر actionها).
- **مرحله بعد:** آماده شروع **فاز ۵ — پایداری، تست استرس، بسته‌بندی شخصی و تحویل نهایی** پس از دستور کاربر.
