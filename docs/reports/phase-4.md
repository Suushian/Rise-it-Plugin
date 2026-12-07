# Phase 4 Report — RiseIt

## خلاصه
- **فاز:** فاز ۴ — صیقل UI/UX مینیمال و حرفه‌ای (`docs/05-roadmap.md` و `docs/04-ux-spec.md`)
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commit اصلی کد:** `95b334e` (`95b334efd3e2ad1dc2bedc503ce1a0e10c04a6d5`) — پالت WCAG 2.1 AA تست‌شده (`PaletteTokens.h`)، صیقل کامل `RiseItLookAndFeel` و آیکون‌های برداری، waveform دولایه Peak + RMS با پیش‌نمایش منحنی rise و دستگیره‌های pill/timestamp، منوی راست‌کلیک (Context Menu) روی همه کنترل‌ها، میانبرها و ناوبری کامل کیبورد، پشتیبانی مقیاس DPI (`100% / 125% / 150% / 200%`)، دکمه بازیابی خطای درون‌خطی و تست‌های `tests/test_phase4.cpp`.
- **CI (Windows MSVC x64):** Run **`#47841533105`** (`success` در `5m32s`، Job `146706189839`)، آرتیفکت **`RiseIt-Windows-x64-VST3`** (ID: **`16070071369`**، `4,542,354` بایت ≈ `4.33 MiB`، `/MT`).
- **دانلود مستقیم آرتیفکت:** `https://github.com/Suushian/Rise-it-Plugin/actions/runs/47841533105/artifacts/16070071369`
- **وضعیت کلی:** **`PARTIAL`** *(تمامی بررسی‌های خودکار — کامپایل strict روی Linux GCC و Windows MSVC، **`33/33`** test case / **`11,119/11,119`** assertion در `doctest`، بنچمارک **`16/16`** بدون برش لاگ، ماتریس **`30/30 PASS`** و **`pluginval v1.0.4` سطح ۵** — با موفقیت کامل **`PASS`** شدند؛ **بررسی بصری، تست مقیاس DPI (`100%–200%`) و تست usability (< 30 s) در FL Studio 26 روی Windows 11 x64** توسط کاربر باقی مانده است).*

> یادداشت: PR #5 فاز ۳ با وضعیت **`PASS`** به `main` مرج شد (merge commit `67d94fe74a5ad2490bb64d3f111f23b8f6e9959a`، CI روی `main` با شناسه **`#47838672244`** `success`).

## محیط تست
- **محیط توسعه / تست واحد (Linux):** Debian 12 x86_64، `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror -pthread`).
- **CI Build (Windows):** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`، Release)، Run **`#47841533105`** (`https://github.com/Suushian/Rise-it-Plugin/actions/runs/47841533105`).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6` (`654bdbc7`)، `signalsmith-stretch 1.4.0` (`a670068d`)، `signalsmith-linear 0.6.4` (`de55e6a5`)، `doctest v2.5.3` (`2d0a9359`).
- **سیستم هدف کاربر (در انتظار تأیید بصری/DPI):** Windows 11 x64 + FL Studio 26.

## کارهای انجام‌شده

### ۱. پالت رنگی مینیمال و تضمین کنتراست WCAG 2.1 AA (`src/common/PaletteTokens.h`, `src/ui/Theme.h`)
در ممیزی فاز ۳ مشخص شد رنگ `textDim` قبلی (`#64748b`) روی `surface`/`surfaceAlt` کنتراست حدود `2.9–3.1:1` داشت و زیر معیار **WCAG AA (`4.5:1`)** بود. تمام رنگ‌ها در هدر مستقل `PaletteTokens.h` متمرکز و در `tests/test_phase4.cpp` به‌صورت خودکار تست شدند:

| توکن | کد Hex | کنتراست روی `kBg` (`#13151a`) | کنتراست روی `kSurface` (`#1b1e25`) | کنتراست روی `kSurfaceAlt` (`#22262f`) | وضعیت |
|------|--------|-------------------------------|------------------------------------|---------------------------------------|-------|
| `kTextPrimary` | `#f1f5f9` | `16.67:1` | `15.23:1` | `13.83:1` | **AAA** |
| `kTextMuted` | `#a3b1c6` | `8.40:1` | `7.67:1` | `6.97:1` | **AA+** |
| `kTextLabel` | `#8c9cb3` | `6.54:1` | `5.97:1` | `5.43:1` | **AA** |
| `kTextDim` | `#7e8ea5` | `5.48:1` | `5.00:1` | `4.54:1` | **AA** |
| `kAccent` | `#38bdf8` | `8.52:1` | `7.79:1` | `7.07:1` | **AAA** |
| `kAccentText` | `#7dd3fc` | `10.95:1` | `10.00:1` | `9.09:1` | **AAA** |
| `kOk` | `#34d399` | `9.50:1` | `8.68:1` | `7.88:1` | **AAA** |
| `kWarn` | `#fbbf24` | `10.94:1` | `9.99:1` | `9.07:1` | **AAA** |
| `kDanger` | `#f87171` | `6.60:1` | `6.03:1` | `5.48:1` | **AA** |

### ۲. صیقل بصری، تایپوگرافی و `RiseItLookAndFeel` (`src/ui/Theme.h`, `src/plugin/PluginEditor.{h,cpp}`)
- **نشان برداری برند (`drawBrandMark`)** کنار `RiseIt` در هدر و **آیکون‌های برداری pure-ASCII** جدید (`drawUploadWaveIcon`, `drawArrowRightIcon`, `drawLockIcon`, `drawChevronIcon`) — بدون هیچ emoji یا کاراکتر غیر-ASCII (`AD-11`).
- **رفع ایراد بصری اسلایدر `BPM` (`LinearBar`):** قبلاً `drawLinearSlider` برای `LinearBar` هم دایره thumb را روی متن BPM می‌کشید؛ اکنون `LinearBar` به‌عنوان یک pill عددی تمیز با نوار پیشرفت باریک در لبه پایین و حلقه focus رندر می‌شود.
- **بازطراحی `ComboBox` و `PopupMenu`:** `drawComboBox`، `drawPopupMenuItem` و `drawPopupMenuSectionHeader` هم‌سبک با بدنه تیره/گرافیتی همراه با chevron برداری و تیترهای tracked.
- **ارتقای `MacroKnob` و اسلایدر `Intensity`:**
  - گرادیان ظریف دیسک داخلی، هاله نرم هنگام hover/drag، pill تیره پشت عدد خوانا و حساسیت یکنواخت (`setMouseDragSensitivity(145)`).
  - **نقطه مرجع Preset (`riseit_preset_norm`):** روی قوس خارجی ۶ ناب اصلی و نوار `Intensity`، موقعیت مقدار preset کارخانه‌ای فعال را با یک تیک ظریف نشان می‌دهد تا پس از تغییر، فاصله از preset بلافاصله دیده شود.
- **گروه‌بندی بصری کشوی `Advanced`:** افزودن جداکننده‌های ظریف افقی و عمودی بین گروه‌های منطقی (`Curve/Shape | Seed`، `Filter Sweep | Stutter`، `Noise | Space | Mono Safety`)، دکمه `ChevronToggleButton` (به‌جای `[+]`/`[-]`) و تنظیم پویا `setResizeLimits` هنگام باز/بسته شدن تا در هیچ ابعادی هم‌پوشانی یا برش رخ ندهد (`836x556` بسته / `836x716` باز؛ حداقل `768x516` / `768x676`).
- **تأیید خلوت بودن سطح اول (`docs/04-ux-spec.md`):** دقیقاً **۷ ماکروی صدا** (`Intensity`, `Pitch`, `Stutter`, `Filter`, `Space`, `Width`, `Level`) + **۴ سوئیچ compact** (`Bars`, `Mode`, `End`, `Noise`) + نوار اکشن اصلی (`Preview`, `Render`, `Drag WAV to Playlist`, `Reveal`).

### ۳. ارتقای Waveform و پیش‌نمایش منحنی (`src/dsp/SourceManager.{h,cpp}`, `src/ui/WaveformView.{h,cpp}`)
- افزودن فیلد **`rms`** به `dsp::WaveformBucket` و رندر **دولایه Peak + RMS core** برای تشخیص سریع ترنزینت‌ها در برابر بافت‌های پیوسته.
- **پیش‌نمایش ظریف منحنی Riser (`setCurvePreview`):** نمایش خط‌چین منحنی `Linear / Exponential / S-Curve` (متأثر از `Bend` و `Intensity`) روی بازه انتخابی.
- **دستگیره‌های pill قابل درگ + برچسب زمان شناور (`0.00s` / `1.85s`):** هنگام hover، drag یا وقتی سمپل trim شده است نمایش داده می‌شوند.
- **حالت `Empty` بهبودیافته:** آیکون برداری موج، راهنمای دقیق و اشاره به میانبر `Ctrl+O`.

### ۴. منوهای راست‌کلیک (Context Menus — کاملاً ناهمزمان / غیر-modal)
- **تمام ناب‌ها و اسلایدرها (`SliderContextMenu` — ۱۶ اسلایدر و ۶ ناب):**
  - `Reset to Preset (<val>)` *(وقتی preset کارخانه‌ای فعال است و مقدارش با پیش‌فرض فرق دارد)*
  - `Reset to Default (<val>)`
  - `Copy Value (<val>)` → کپی در کلیپ‌بورد سیستم
  - نکته راهنما: `Shift + drag for fine adjust`
  - *(ترتیب تخریب ایمن: `sliderMenus_` و `contextMenu_` پس از تمام `juce::Slider`ها تعریف شده‌اند تا `MouseListener` همیشه پیش از نابودی اسلایدر جدا شود.)*
- **`WaveformView`:** `Reset Region (Full Sample)`، `Preview Source Region`، `Load Different Sample...`، `Clear Sample`.
- **`ExternalDragButton` (در حالت `Ready`):** `Reveal in Windows Explorer`، `Copy File Path` / `Copy All File Paths`.

### ۵. ناوبری و میانبرهای کیبورد (بدون تداخل با `TextEditor`)
| میانبر | عملکرد |
|--------|--------|
| `Space` | شروع / توقف `Preview` (`Shift+Space`: پخش منبع خام در حالت `Ready`) |
| `Enter` | اجرای `Render` / `Re-Render` |
| `Esc` | بستن `Settings`، یا لغو `Render` فعال، یا توقف `Preview` |
| `Ctrl+O` | باز کردن پنجره `Browse` برای انتخاب سمپل |
| `Ctrl+S` | ذخیره `User Preset` (`.json`) |
| `A` | باز / بسته کردن کشوی `Advanced` |
| `1` – `5` | انتخاب سریع واریاسیون Batch (`#1..#5`) در حالت `Ready` |
| `Left` / `Right` *(روی Waveform)* | جابه‌جایی marker شروع (`Alt` = marker پایان، `Shift` = گام ۵×) |
| `R` / `Home` *(روی Waveform)* | ریست بازه به کل سمپل |
| `Enter` / `Space` *(روی Drag آماده)* | فراخوانی `Reveal in Explorer` به‌عنوان fallback کیبوردی |

*(حلقه focus واضح با رنگ accent برای تمام دکمه‌ها، `ComboBox`ها، ناب‌های چرخان، اسلایدرهای افقی/BPM، `VectorIconButton`، `WaveformView` و `ExternalDragButton` پیاده‌سازی شده است.)*

### ۶. مقیاس DPI (`100% / 125% / 150% / 200%`) (`src/ui/SettingsOverlay.{h,cpp}`, `PluginEditor.{h,cpp}`)
- اتصال فیلد ذخیره‌شده `GlobalSettings::uiScalePercent` در `%APPDATA%/RiseIt/settings.json` به دکمه‌های segmented (`100%`, `125%`, `150%`, `200%`) داخل `SettingsOverlay`.
- override امن `setScaleFactor(float newScale)` با جداسازی `hostScale_` از `userScale_` و گارد re-entrancy (`applyingScale_`): در حالت پیش‌فرض `100%`، مقیاس DPI میزبان (FL Studio / Windows) عیناً حفظ می‌شود و در صورت نیاز کاربر می‌تواند ضریب اضافی انتخاب کند.
- افزودن نوار راهنمای فشرده میانبرهای کیبورد و بستن با `Esc` در `SettingsOverlay`.

### ۷. بازبینی کامل هر ۷ State رابط کاربری
| State | Badge | `Preview` | `Render` | `Drag WAV to Playlist` | نکته UX |
|-------|-------|-----------|----------|------------------------|---------|
| **Empty** | `EMPTY` | غیرفعال | غیرفعال | غیرفعال (`Load a sample first`) | drop zone با آیکون برداری + `Ctrl+O` |
| **Loaded** | `LOADED` | `Preview Source` | **Hero آبی (`Render`)** | غیرفعال (`Click Render first`) | نمایش حجم state فشرده (FLAC) |
| **Rendering** | `RENDERING` | غیرفعال | **قرمز (`Cancel`)** | غیرفعال (`Rendering...`) | progress bar زنده + درصد + `Esc` |
| **Ready** | `READY` | `Preview Riser` + `[Src]` | ثانویه آرام (`Re-Render`) | **Hero آبی با گرادیان، grip و فلش** | تمرکز کامل روی drag؛ نمایش metrics در status و batch strip |
| **Stale** | `STALE` | `Preview Source` | **Hero کهربایی (`Re-Render`)** | **قفل با آیکون قفل (`AD-12`)** | پیام دقیق تغییر BPM یا پارامتر |
| **Error** | `ERROR` | مطابق وجود منبع | فعال در صورت وجود منبع | غیرفعال (`Unavailable (Error)`) | دکمه درون‌خطی **`Retry` / `Browse...`** در status bar |
| **Dragging** | `DRAGGING` | — | — | **سبز فعال (`Dragging to FL Studio...`)** | پیام راهنمای رهاسازی روی Playlist |

## نتایج تست‌ها و Windows CI
- **ممیزی استاتیک:** `53` فایل `src/` و `5` فایل `tests/` همگی در `CMakeLists.txt` ثبت شده‌اند؛ `0` بایت غیر-ASCII در `src/plugin/` و `src/ui/`؛ فراخوانی `setSize()` در انتهای constructor حفظ شده است.
- **Linux GCC 12.2.0 (`-Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror`):** `0` warning، **`33/33`** test case، **`11,119/11,119`** assertion — **`PASS`**.
- **Windows MSVC x64 CI — Run [`#47841533105`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47841533105) (`success` در `5m32s`):**
  - `doctest`: **`33/33`** test case، **`11,119/11,119`** assertion — **`PASS`**
  - `riseit_bench` (هر ۱۶ سناریو کامل و بدون برش در annotation): **`PASS`**
    - `4 bar @ 128 Stretch`: `210.4 ms` (`35.7x RT`) | `Tape`: `114.1 ms` (`65.7x RT`)
    - `Preset: Vocal Lift` (`9.30 s`): **`319.5 ms` (`29.1x RT`)**
    - `Preset: Drum Roll 1/64` (`5.52 s`): **`258.2 ms` (`21.4x RT`)**
    - `Preset: Air Wash Ring` (`17.98 s`): **`756.8 ms` (`23.8x RT`)**
    - `Preset: Hyper Tape +24` (`6.40 s`): **`285.6 ms` (`22.4x RT`)**
    - `Peak process RSS`: **`115.3 MB`** (`NFR-07 < 300 MB`)
  - `riseit_bench.exe --matrix`: **`30/30 PASS`** (`Peak RSS: 26.6 MB`)
  - `pluginval v1.0.4` سطح ۵ (شامل Editor open/close، Editor Automation و State): **`SUCCESS`**
  - آرتیفکت **`RiseIt-Windows-x64-VST3`**: ID **`16070071369`** (`4,542,354` بایت ≈ `4.33 MiB`، `/MT`)

## چک‌لیست تست دستی کاربر در FL Studio 26 (Windows 11 x64)
1. **نصب:** دانلود و استخراج آرتیفکت `16070071369` و نصب با `tools/install-vst3.ps1`.
2. **ظاهر و خوانایی:** بررسی نشان `RiseIt`، فیلد `BPM` (بدون دایره thumb روی عدد)، منوی `Preset`، waveform دولایه Peak/RMS + منحنی پیش‌نمایش خط‌چین + برچسب‌های زمان هنگام trim، نقطه مرجع preset روی ناب‌ها، و جداکننده‌های کشوی `Advanced`.
3. **Context Menu و Double-Click:** راست‌کلیک روی یک ناب (`Reset to Preset` / `Reset to Default` / `Copy Value`)، روی `WaveformView`، و روی دکمه `Drag WAV to Playlist` (در حالت `Ready`).
4. **کیبورد:** تست `Space` (`Shift+Space`)، `Enter`، `Esc`، `A` (کشوی Advanced)، `Ctrl+O`، `1–5` در حالت Batch و کلیدهای `Tab` (حلقه focus). *(توجه: در FL Studio 26 برای ارسال کلیدها به پلاگین، مطمئن شوید گزینه «Keep focus» / فوکوس پنجره VST فعال است.)*
5. **مقیاس DPI (`100% / 125% / 150% / 200%`):** باز کردن چرخ‌دنده `Settings` و تست ضرایب مختلف `UI Scale` (و بازگشت به `100%` پس از تست) برای اطمینان از عدم شکستن layout یا ناخوانایی متن.
6. **تست سریع ۷ State و معیار `< 30 s`:** رها کردن یک سمپل → `Render` → `Drag` به Playlist (زیر ۳۰ ثانیه بدون راهنما)، تغییر یک پارامتر برای دیدن حالت `Stale` (آیکون قفل روی Drag + دکمه کهربایی `Re-Render`).

## محدودیت‌های شناخته‌شده و فاز بعدی
- **در انتظار تأیید بصری/DPI کاربر روی Windows 11 + FL Studio 26** (دلیل وضعیت `PARTIAL`).
- **اسکرین‌شات خودکار:** به دلیل headless بودن محیط Linux و Windows CI، اسکرین‌شات واقعی پنجره FL Studio 26 فقط روی سیستم کاربر قابل ثبت است.
- **فاز بعدی — فاز ۵ (پایداری، بسته‌بندی شخصی و تحویل نهایی):** تست‌های استرس (`60 s / 50 MB`، فایل‌های خراب/truncate، تغییر سریع پارامتر، cancel/render مکرر)، save/load چندباره `.flp`، بهبود اسکریپت build/install، changelog، راهنمای کوتاه استفاده و گزارش نهایی `docs/reports/phase-5.md`.
