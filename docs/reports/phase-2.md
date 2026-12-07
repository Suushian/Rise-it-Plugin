# Phase 2 Report — RiseIt

## خلاصه
- **فاز:** فاز ۲ — اتصال VST3 و workflow حداقلی قابل استفاده در FL Studio 26
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commitهای اصلی:**
  - `ca96ea5` — اتصال کامل `riseit_dsp` به `PluginProcessor` و `PluginEditor`، پیاده‌سازی state باینری `RSIT` v1 با انکودینگ **FLAC 24-bit** (+ fallback WAV و `gainScale` برای `32-bit float`)، `SettingsManager` (`%APPDATA%/RiseIt/settings.json`)، پخش‌کننده lock-free `PreviewPlayer`، رابط کاربری مینیمال انگلیسی (`src/ui/`) و تست‌های `tests/test_phase2.cpp`.
- **Pull Request:** PR #4 (`arena/3608123c-rise-it-plugin` → `main`)
- **وضعیت کلی:** **`PASS`** *(تمام buildها، تست‌های واحد روی Linux/Windows، بنچمارک، `pluginval v1.0.4` سطح ۵ و **تست دستی end-to-end در FL Studio 26 روی Windows 11 x64 توسط کاربر** با موفقیت کامل **PASS** شدند).*

> یادداشت: دو اجرای CI پس از merge PR #3 فاز ۱ (`#47813227021` روی `main` و `#47813157065` روی PR) نیز هر دو با وضعیت **`success`** تکمیل شدند.

## محیط تست
- **محیط توسعه / تست واحد (Linux):** Debian 12 x86_64، `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror -pthread`).
- **CI Build (Windows):** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`)، Run **`#47816093615`** (Job `146618529061`، زمان کل `4m26s`).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6` (`FlacAudioFormat` و `MP3AudioFormat` فعال)، `signalsmith-stretch 1.4.0`، `signalsmith-linear 0.6.4`، `doctest v2.5.3` (`AD-18`).
- **سیستم هدف کاربر:** **Windows 11 x64 + FL Studio 26** — تأییدشده توسط کاربر (`2026-12-07`: «همه چیز کار کرد و درست بود»).

## کارهای انجام‌شده
- **کانتینر باینری `RSIT` v1 بدون Base64 (`src/common/StateContainer.{h,cpp}` — `AD-05`):**
  - بسته‌بندی و بازگشایی امن `magic "RSIT"`, `containerVersion = 1`, `metadataJsonLen`, `UTF-8 JSON`, `embeddedAudioLen`, `raw FLAC/WAV bytes` با سقف‌های سخت (`16 MiB` متادیتا، `128 MiB` صوت) و حفاظت کامل در برابر integer overflow / truncation.
  - تابع `computeEmbedGainScale(peakLinear)` برای حفظ headroom فایل‌های **`32-bit float` بالای `0 dBFS`** داخل FLAC 24-bit (تقسیم بر `gainScale` پیش از encode و ضرب مجدد هنگام restore).
- **مدیریت تنظیمات سراسری (`src/common/SettingsManager.{h,cpp}`):**
  - ذخیره در `%APPDATA%/RiseIt/settings.json` خارج از فایل پروژه `.flp` (با نوشتن اتمیک و retry/backoff برای OneDrive/AV).
  - پشتیبانی escape/unescape کامل مسیرهای ویندوز (`\`، `"`، فاصله)، مسیرهای Unicode با `u8string()` (بدون استثنای codepage روی نام‌های کاربری غیرلاتین)، `exportSampleRate` (`0` = Follow Host / `44100` / `48000`) و تشخیص خودکار مسیرهای OneDrive (`isLikelyOneDrivePath`).
- **پخش‌کننده Preview کاملاً Lock-Free (`src/dsp/PreviewPlayer.{h,cpp}` — `FR-23`, `AD-14`):**
  - صفر allocation و صفر lock روی audio thread؛ استفاده از ۱۶ اسلات حلقوی با توکن اتمیک ۶۴بیتی `(generation << 8) | slotIndex` و الگوی hazard-pointer (`memory_order_seq_cst`) برای جلوگیری از torn-read و آزادسازی حافظه خارج از audio thread (`collectRetired()`).
  - میکس ایمن روی سیگنال pass-through (پشتیبانی استریو و مونو)، تبدیل نرخ نمونه‌برداری خطی (مثلاً کلیپ `44.1 kHz` روی میزبان `48 kHz`)، پخش بازه trimشده `[regionStart, regionEnd]`، fade-in/fade-out `3 ms` ضد کلیک، و انتشار اتمیک موقعیت playhead `[0..1]`.
- **اتصال کامل `PluginProcessor` (`src/plugin/PluginProcessor.{h,cpp}`):**
  - ماشین وضعیت کامل (`Empty`, `Loaded`, `Rendering`, `Ready`, `Stale`, `Error` + وضعیت `Dragging` در UI).
  - ورود سمپل با اولویت `SourceManager` برای WAV/AIFF (حفظ unclipped float32 بالای `0 dBFS`) و fallback به `juce::AudioFormatManager` برای FLAC/MP3؛ اعمال سقف `60 s / 50 MB`.
  - مدیریت `syncToHostBpm` / `manualBpm` و تشخیص خودکار تغییر BPM یا sample rate میزبان → انتقال فوری به **`Stale`** و لغو job فعال.
  - توالی `submitSeq` یکنوا برای جلوگیری کامل از race condition هنگام تکمیل سریع jobهای پشت‌سرهم.
  - پیاده‌سازی `getStateInformation` / `setStateInformation` با **FLAC 24-bit** واقعی (`juce::FlacAudioFormat` + `AudioFormatWriterOptions` در JUCE 9.0.6)، کش باینری embed برای سرعت بالای autosave در FL Studio، fallback خودکار به WAV 24-bit، و سازگاری با state قدیمی فاز ۰.
  - پخش Preview هوشمند: منبع خامِ trimشده در حالت `Loaded`/`Stale` (با تضعیف ایمن اگر peak منبع بالای `-1 dBFS` باشد) و خروجی رندرشده (شامل واریاسیون انتخابی `#1..#N` در حالت Batch) در حالت `Ready` (+ امکان سوییچ سریع با `Src` یا `Shift+Click`).
- **رابط کاربری مینیمال تیره و کاملاً انگلیسی (`src/ui/` + `src/plugin/PluginEditor.{h,cpp}` — `AD-11`, `AD-12`, pure ASCII):**
  - `src/ui/Theme.h`: پالت زغالی/گرافیتی، `RiseItLookAndFeel` (دکمه‌ها، rotary knobهای دوقطبی/تک‌قطبی، اسلایدر `Intensity`) و آیکون‌های برداری خالص (`Gear`, `Folder`, `DragGrip`) بدون هیچ emoji یا کاراکتر غیر-ASCII.
  - `src/ui/WaveformView.{h,cpp}`: نمایش waveform با هایلایت بازه انتخابی، drop zone برای drag-in از Explorer، دستگیره‌های قابل درگ `Start` / `End` / جابه‌جایی کل بازه، `double-click` برای reset، و خط زنده `playhead`.
  - `src/ui/ExternalDragButton.{h,cpp}`: درگ خارجی WAV تکی یا Batch (`canMoveFiles = false`)، **اکیداً غیرفعال** در همه حالت‌ها جز `Ready` (`AD-12`)، همراه با بررسی وجود فایل پیش از شروع drag.
  - `src/ui/SettingsOverlay.{h,cpp}`: پنجره داخلی غیر-modal (بازشونده با آیکون چرخ‌دنده) برای تغییر/ریست پوشه Export، نمایش نکته راهنما هنگام انتخاب پوشه OneDrive، و انتخاب نرخ نمونه‌برداری خروجی.
  - `PluginEditor`: هدر (`BPM` + `Sync` + `Settings`)، waveform + `Browse`/`Clear`، نوار ساختار (`Bars 1/2/4/8/16`, `Mode Stretch/Tape`, `End Cut/Ring` + `Tail`, `Batch 1x/3x/5x`)، ماکروهای فعال (`Intensity`, `Pitch`, `Filter`, `Resonance`, `Level`)، کشوی بازشونده `Advanced [+/-]` (`Curve`, `Bend`, `HP/LP Start-End`, `Seed` + `Rand`)، نوار انتخاب واریاسیون در حالت Batch (`#1..#N` + `Drag #N`)، نوار اکشن (`Preview`, `Src`, `Render/Re-Render/Cancel`, `Drag WAV to Playlist`, `Reveal`)، نوار پیشرفت و نوار وضعیت با badge رنگی.
- **گارد خطای MSVC در CI:** افزودن خلاصه‌سازی `::error::` برای مرحله `cmake --build` در `.github/workflows/windows-build.yml`.

## خروجی‌ها
- **ماژول‌های جدید و ویرایش‌شده:**
  - `src/common/StateContainer.{h,cpp}`
  - `src/common/SettingsManager.{h,cpp}`
  - `src/dsp/PreviewPlayer.{h,cpp}`
  - `src/ui/Theme.h`
  - `src/ui/WaveformView.{h,cpp}`
  - `src/ui/ExternalDragButton.{h,cpp}`
  - `src/ui/SettingsOverlay.{h,cpp}`
  - `src/plugin/PluginProcessor.{h,cpp}`
  - `src/plugin/PluginEditor.{h,cpp}`
  - `tests/test_phase2.cpp`
  - `CMakeLists.txt` و `.github/workflows/windows-build.yml`
- **Build / Artifact آماده دانلود و تست در FL Studio 26:**
  - Workflow Run: **`#47816093615`** (`https://github.com/Suushian/Rise-it-Plugin/actions/runs/47816093615`)
  - Artifact: **`RiseIt-Windows-x64-VST3`** — ID **`16058740597`** (**`4,455,307` بایت ≈ `4.25 MiB`**، static `/MT`، شامل `RiseIt.vst3`، `install-vst3.ps1` و `pluginval-report.txt`، انقضا `2027-01-06T12:07:32Z`).
- **مستندات به‌روزشده:** `docs/reports/phase-2.md`، `docs/05-roadmap.md`، `README.md`.

## تست‌ها
| تست | محیط | نتیجه | توضیح |
|---|---|---|---|
| `riseit_tests` (`test_common` + `test_dsp` + `test_phase2`) | Linux `g++ 12.2.0` (`-O2 -Werror -Wshadow -Wsign-conversion`) | **PASS** | **`22 / 22`** test case، **`8897 / 8897`** assertion، **0 warning** |
| `riseit_tests` (`Release` x64) | GitHub Actions `windows-latest` / MSVC `/W4` (`#47816093615`) | **PASS** | **`22 / 22`** test case، **`8897 / 8897`** assertion |
| `riseit_bench` (۱۲ سناریو) | Windows MSVC CI (`#47816093615`) | **PASS** | `4 bar @ 128 Stretch` = **`185.2 ms` (`40.5×` RT)**، `Tape` = **`106.4 ms` (`70.5×` RT)**، `60s src` = **`205.8 ms`**، Peak RSS = **`115.2 MB`** |
| `RiseIt_VST3` build (`/MT` Release) | Windows MSVC CI (`#47816093615`) | **PASS** | کامپایل و لینک کامل با اولین تلاش |
| `pluginval v1.0.4` (سطح سخت‌گیری ۵) | Windows MSVC CI (`#47816093615`) | **PASS** | پاس کامل: `Audio processing`, `Plugin state`, `Automation`, `Editor Automation`, `Automatable Parameters`, `vst3 validator`, bus layout |
| Pure ASCII check (`src/plugin/`, `src/ui/`) | Linux Python script | **PASS** | صفر بایت غیر-ASCII (ایمن در برابر font/encoding ویندوز) |
| تست دستی end-to-end در **FL Studio 26** | Windows 11 x64 کاربر | **PASS** | تأییدشده توسط کاربر («همه چیز کار کرد و درست بود») با Artifact ID `16058740597` |

## اعداد و اندازه‌گیری‌ها
- **زمان رندر مرجع (`4 bar @ 128 BPM @ 48 kHz`، Windows CI `#47816093615`):**
  - `1s src` Stretch: **`185.2 ms`** (`40.5×` RT) | Tape: **`106.4 ms`** (`70.5×` RT)
  - `60s src` Stretch: **`205.8 ms`** (`36.4×` RT) | Tape: **`124.3 ms`** (`60.3×` RT)
  - `60s src | 16 bar @ 70 BPM` (`54.86 s` out): Stretch **`1355.0 ms`** (`40.5×` RT) | Tape `+24 st` **`794.9 ms`** (`69.0×` RT)
  - `4s hot (+6 dBFS) | limit`: **`187.7 ms`** (`40.0×` RT)، Peak **`-1.07 dBFS`** / 4× True Peak **`-1.06 dBTP`**
- **مصرف حافظه (Peak Working Set):** **`115.2 MB`** (`NFR-07 < 300 MB`).
- **حجم بسته `.vst3` (zip artifact):** `4.25 MiB` (با لینک استاتیک `/MT`).
- **حجم state باینری FLAC نمونه:** پس از ذخیره `.flp` در FL Studio روی نوار وضعیت نمایش داده و در به‌روزرسانی نهایی فاز ۲ ثبت می‌شود.

## چک‌لیست تست دستی در FL Studio 26 (کاربر)
1. دانلود Artifact **`RiseIt-Windows-x64-VST3`** از Run `#47816093615` و نصب با `install-vst3.ps1` (یا کپی دستی `RiseIt.vst3` در `%CommonProgramFiles%\VST3`).
2. باز کردن `RiseIt` روی یک Mixer track در FL Studio 26 و اطمینان از **باز شدن بدون کرش**، خوانا بودن فونت‌ها/دکمه‌ها و برقراری **audio pass-through** (صدای کانال قطع نشود).
3. انداختن یک سمپل (WAV/AIFF/FLAC/MP3) با **drag-in از Explorer** یا **Browse**؛ بررسی نمایش waveform و اطلاعات فایل.
4. جابه‌جایی دستگیره‌های **Start/End** روی waveform و زدن **`Preview Source`** (شنیدن فقط بازه انتخاب‌شده + حرکت خط playhead).
5. تنظیم `Bars` (مثلاً `4`)، `Mode` (`Stretch` و `Tape`)، `Pitch`، `Filter` و زدن **`Render`**؛ بررسی رفتن وضعیت به `READY`، شنیدن خروجی با **`Preview Riser`** و تست دکمه **`Src`** برای A/B با منبع خام.
6. کشیدن دکمه **`Drag WAV to Playlist`** به Playlist و بررسی هم‌راستایی دقیق طول روی grid (4 bar دقیق).
7. تغییر **BPM در FL Studio** یا یکی از knobها → بررسی رفتن فوری وضعیت به **`STALE`** و **غیرفعال شدن دکمه Drag** (`AD-12`)؛ سپس زدن **`Re-Render`** و بررسی ساخت نسخه `v02` بدون overwrite شدن `v01`.
8. تست **Batch (`3x`)**: رندر ۳ واریاسیون، انتخاب `#1..#3` برای Preview/Drag تکی و همچنین درگ هم‌زمان `Drag 3 WAVs to Playlist`.
9. باز کردن آیکون **Settings (چرخ‌دنده)**، تست تغییر مسیر **Export Folder** (در صورت تمایل به یک مسیر محلی بیرون از OneDrive مثل `C:\RiseIt\Exports`) و بررسی باقی ماندن تنظیم پس از بستن/باز کردن پلاگین.
10. **تست Save/Load `.flp`:** ذخیره پروژه در FL Studio، **جابه‌جا یا حذف موقت فایل سمپل اصلی** (یا تست با یک فایل `32-bit float`)، بستن و باز کردن مجدد پروژه → اطمینان از بازیابی کامل waveform/سمپل (FLAC embedded) و پارامترها و امکان `Render` مجدد.

## تصمیم‌ها
- **عدم افزودن knobهای خاموش/نمایشی برای فاز ۳:** در سطح اول فاز ۲ فقط کنترل‌های واقعاً متصل به DSP (`Intensity`, `Pitch`, `Filter`, `Resonance`, `Level`) قرار گرفته‌اند؛ `Stutter`, `Space`, `Width` و `Noise` در فاز ۳ هم‌زمان با پیاده‌سازی DSP خود اضافه می‌شوند تا UI صادقانه و خلوت بماند.
- **الگوی hazard-pointer در `PreviewPlayer`:** به جای `std::atomic<std::shared_ptr>` یا mutex، از توکن اتمیک ۶۴بیتی + پرچم `inAudioUse` با `memory_order_seq_cst` استفاده شد تا lock-free بودن در هر دو GCC و MSVC با `static_assert` تضمین شود.
- **مسیرهای Unicode-safe در `SettingsManager::isLikelyOneDrivePath`:** استفاده از `path.u8string()` به‌جای `path.string()` برای جلوگیری از خطای تبدیل codepage ویندوز روی نام‌های کاربری غیرلاتین.

## مشکلات و ریسک‌ها
- **نکته فاز ۳:** در حالت `End: Ring` هنوز ماژول `Space` (reverb/delay) اضافه نشده، بنابراین بخش tail پس از bar line فعلاً سکوت دقیق (`0.0f`) است.
- **چند فایل WAV قدیمی `32-bit float` یا فرمت‌های خاص:** از طریق `SourceManager` و fallback `AudioFormatManager` پوشش داده شده‌اند؛ نتیجه واقعی روی سمپل‌های کاربر در چک‌لیست دستی بالا تأیید خواهد شد.
- **هشدار غیرمسدودکننده CI:** Node.js 20 deprecation در `actions/{checkout,cache,upload-artifact}@v4`.

## شرط پایان فاز
- [x] `PluginProcessor`: audio pass-through، خواندن `AudioPlayHead` با `std::atomic`، state باینری `RSIT` v1 با FLAC 24-bit + `gainScale`.
- [x] `SettingsManager` برای ذخیره سراسری مسیر Export در `%APPDATA%/RiseIt/settings.json`.
- [x] UI حداقلی انگلیسی (`AD-11`) شامل drop/browse، waveform با region markers، `Bars`/`BPM`/`Mode`/`End`/`Batch` و ماکروهای اصلی + `Advanced`.
- [x] پخش **Preview** lock-free برای منبع خام (`Loaded`/`Stale`) و خروجی رندرشده (`Ready`).
- [x] مدیریت دقیق وضعیت `Stale` و غیرفعال‌سازی Drag (`AD-12`) + `Reveal in Explorer`.
- [x] Build موفق `.vst3` روی CI ویندوز + `22/22` تست واحد (`8897/8897` assertion) + `pluginval v1.0.4` سطح ۵.
- [x] **تست دستی end-to-end در FL Studio 26** (شامل save/load پروژه `.flp`، پخش Preview، حالت `Stale`/غیرفعال شدن Drag، تنظیمات سراسری Export و Batch `3x`) — **تأییدشده توسط کاربر (`PASS`)**.

## فاز بعدی
- **فاز ۳ — کاربردی‌سازی موزیکال و presetها:**
  - `Stutter` (شتاب‌گیری پله‌ای روی grid با سقف crossfade ایمن در نرخ‌های سریع مثل `1/64` @ `174 BPM`).
  - `Space` (reverb/delay)، `Width` (M/S + Side HPF زیر `120 Hz`)، `Noise layer` با فیلتر اختصاصی و تفکیک کامل `Cut` / `Ring` نسبت به `Space` (`AD-10`).
  - حداقل **۱۰ preset** موزیکال (`Vocal Lift`, `Lead Rise`, `Drum Roll`, `Tape Up`, `Air Wash`, `Dark Tension`, `Wide Bloom`, `Snare Build`, `Noise Climb`, `Subtle Transition`).
  - ارتقای **Batch Variation (`1 / 3 / 5`)** با واریاسیون‌های موزیکال‌تر و اجرای **ماتریس ۳۰ سناریو** (`≥ 27/30`).
- **آیا اجازه شروع فاز بعد داده شده است؟** خیر — منتظر فرمان کاربر برای شروع فاز ۳.
