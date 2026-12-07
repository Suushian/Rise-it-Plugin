# Phase 0 Report — RiseIt

## خلاصه
- **فاز:** فاز ۰ — Bootstrap، پین کردن dependencyها، CI ویندوز و spike درگ‌این/درگ‌اوت
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commitهای اصلی:**
  - `080ec13` (`feat(bootstrap): add Phase 0 CMake/JUCE VST3 skeleton, drag spike, tests, and Windows CI`)
  - `9549d47` (`fix(plugin): fix null deref on editor open, static MSVC CRT, and add pluginval CI`)
  - `e1abdd1` (`ci: pass absolute output-dir and surface pluginval summary annotations`)
- **CI Run (آخرین اجرای موفق):** [`47803432623`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47803432623) — **`SUCCESS`** (`4m 32s`، همراه با **PASS شدن کامل `pluginval v1.0.4` در strictness level 5**)
- **Pull Request (در صورت وجود):** *(پس از تأیید تست دستی FL Studio 26 یا درخواست کاربر)*
- **وضعیت کلی:** **`PASS`** *(تمام مراحل build ویندوز `/MT`، تست واحد `doctest`، اعتبارسنجی `pluginval v1.0.4` سطح ۵، و تست واقعی لود + spike در **Windows 11 + FL Studio 26** با موفقیت تأیید شد)*

## محیط تست
- **محیط توسعه / واحد:** Linux x86_64 (Debian 12) / `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror`)
- **CI Build:** GitHub Actions `windows-latest` / MSVC x64 (`Release`, `/MT`) — Run [`47803432623`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47803432623) / Job `146575088735`
- **سیستم هدف کاربر (تأییدشده):** **Windows 11 x64** + **FL Studio 26** + **JUCE v9.0.6** (مسیر export پیش‌فرض: `<UserDocuments>\RiseIt\Exports\Phase0Spike`، متصل به OneDrive)

## کارهای انجام‌شده
- ایجاد `.gitignore` مناسب برای پروژه C++/CMake/JUCE.
- تنظیم `CMakeLists.txt` (`CMake 3.24+`, `C++20`, `LANGUAGES C CXX`) با سه هدف:
  - `riseit_common` (کتابخانه خالص C++20 بدون وابستگی به JUCE)
  - `RiseIt` (پلاگین VST3 با `COMPANY_NAME "RiseIt"`, `PLUGIN_MANUFACTURER_CODE Rsit`, `PLUGIN_CODE Rst0`, `VST3_CATEGORIES Fx Tools`, `IS_SYNTH FALSE` + گزینه اختیاری `RISEIT_BUILD_STANDALONE`)
  - `riseit_tests` (تست واحد `doctest` قابل اجرا مستقل از JUCE)
- پین کردن وابستگی‌ها در `cmake/Dependencies.cmake` با URL آرشیو **commit SHA تغییرناپذیر** (`AD-18`):
  - `JUCE 9.0.6` (`654bdbc7a9db0dae90849b44abe91f339e9f0768`)
  - `signalsmith-stretch 1.4.0` (`a670068d9aeb64913331d5cc29337b19a457a7df`)
  - `signalsmith-linear 0.6.4` (`de55e6a50ffcf6f8f43f649692d94691c7025151`)
  - `doctest v2.5.3` (`2d0a9359a60c51affe2a9bebb1be1dca47868151`)
- پیاده‌سازی ماژول‌های پایه در `src/common/`:
  - `RiseItConfig.h` (ثابت‌های `RiseIt`، هدر باینری `RSIT` v1، محدودیت ۶۰s / ۵۰MB، سقف `-1.0 dBTP`)
  - `DeterministicRng.h` (`SplitMix64` مستقل از کامپایلر/پلتفرم؛ `AD-15`)
  - `Timing.h` (محاسبه طول bar/BPM، تفاوت `Cut`/`Ring`، سقف crossfade stutter `≤ 25%`، ضریب سرعت Tape)
  - `ExportNaming.h/.cpp` (فرمت `RiseIt_<bars>bar_<bpm>bpm_<Mode>_v<NN>_seed<SSS>.wav`، نسخه‌گذاری بدون overwrite `vNN` برای تکی و batch، نوشتن atomic با `.tmp.<hex>` و `rename`؛ `AD-03`)
  - `SpikeWavGenerator.h/.cpp` (تولیدکننده و encoder WAV استریو 24-bit PCM ساختگی و click-free با micro-fade `5 ms` و ceiling ایمن `-1.5 dBFS` برای spike تکی و batch سه‌تایی)
- پیاده‌سازی اسکلت JUCE 9.0.6 VST3 در `src/plugin/`:
  - `PluginProcessor.h/.cpp`: audio pass-through استریو/مونو، خواندن `AudioPlayHead` صرفاً در `processBlock` با `std::atomic`، و stub کانتینر باینری `RSIT` v1 برای تست save/load `.flp`.
  - `PluginEditor.h/.cpp`: رابط مینیمال تیره و انگلیسی (`AD-11`) شامل:
    - spike **drag-in** از Windows Explorer (`FileDragAndDropTarget`) + `Browse...` غیرمسدودکننده (`launchAsync`) با نمایش متادیتا و هشدار سقف ۶۰s / ۵۰MB
    - انتخاب `1 / 2 / 4 bars` + تولید atomic فایل‌های spike در `Documents\RiseIt\Exports\Phase0Spike`
    - spike **drag-out تکی** (`Drag 1 WAV to Playlist`, `canMoveFiles = false`)
    - spike **drag-out چندتایی / Batch** (`Drag 3 WAVs to Playlist (Batch)`) + دکمه‌های fallback تکی (`Drag Var #1/#2/#3`)
    - دکمه fallback `Reveal in Explorer` و دکمه `Copy Spike Log`
    - غیرفعال شدن خودکار Drag در حالت `Stale` پس از تغییر BPM یا تعداد bar (`AD-12`)
- راه‌اندازی `.github/workflows/windows-build.yml` (`windows-latest` + MSVC x64، path-filtered + `workflow_dispatch`، همراه با cache آرشیوهای `FetchContent`).
- ایجاد اسکریپت نصب ویندوز `tools/install-vst3.ps1` و راهنمای `docs/BUILD.md`.

## خروجی‌ها
- **فایل‌ها/ماژول‌ها:** `.gitignore`, `CMakeLists.txt`, `cmake/Dependencies.cmake`, `src/common/*`, `src/plugin/*`, `tests/test_common.cpp`, `.github/workflows/windows-build.yml`, `tools/install-vst3.ps1`, `docs/BUILD.md`
- **build / artifact:** **`RiseIt-Windows-x64-VST3`** (Artifact ID **`16050809737`**، حجم zip: **`4,300,055` بایت ≈ `4.10 MiB`** با لینک استاتیک `/MT`، شامل `RiseIt.vst3`، `install-vst3.ps1` و `pluginval-report.txt`، انقضا: `2027-01-06`)
  - لینک دانلود از صفحه run: `https://github.com/Suushian/Rise-it-Plugin/actions/runs/47803432623`
- **مستندات به‌روزشده:** `README.md`, `docs/decisions.md`, `docs/BUILD.md`, `docs/05-roadmap.md`, `docs/reports/phase-0.md`

## تست‌ها
| تست | محیط (CI / دستی) | نتیجه | توضیح |
|---|---|---|---|
| `riseit_tests` (`SplitMix64`, `Timing`, `ExportNaming`, `SpikeWavGenerator`, `signalsmith-stretch 1.4.0`) | Linux sandbox (`g++ 12.2.0`, `-std=c++20 -Werror`) | **PASS** | `5/5` test cases، `4070/4070` assertions، `0` warnings |
| Configure & Build `RiseIt_VST3` (`/MT` static CRT) + `riseit_tests` (`Release`) | GitHub Actions (`windows-latest` / MSVC x64) | **PASS** | Run `47803432623` (`4m 32s`) |
| `ctest --test-dir build -C Release` (`doctest`) | GitHub Actions (`windows-latest` / MSVC x64) | **PASS** | تمام تست‌های واحد روی MSVC پاس شدند |
| **`pluginval v1.0.4` (`--strictness-level 5`)** | GitHub Actions (`windows-latest`) | **PASS** | `Audio processing`, `Plugin state`, `Automation`, `Editor Automation` (باز/resize/بستن واقعی UI), `Basic bus` و bus layoutها همگی **`SUCCESS`** |
| Stage & Upload artifact `RiseIt-Windows-x64-VST3` | GitHub Actions (`windows-latest`) | **PASS** | `4,300,055` بایت (شامل `pluginval-report.txt`) |
| تست اول در FL Studio 26 (بیلد `080ec13`) | دستی (ویندوز کاربر) | **FAIL → FIXED** | کرش `Fruity Wrapper` هنگام باز شدن UI به‌علت `setSize()` پیش از ساخت `batchItemCards_` — در `9549d47` رفع و با `pluginval` تأیید شد |
| تست مجدد در **FL Studio 26** (بیلد `e1abdd1` / Run `47803432623`) | دستی (Windows 11 + FL Studio 26 کاربر) | **PASS** | لود با لاگ `RiseIt v0.1.0 Phase 0 Spike loaded \| Windows 11 \| JUCE v9.0.6`؛ کاربر کارکرد کامل تمام موارد spike (drag-in، تولید WAV، drag-out تکی و batch) را تأیید کرد |

## اعداد و اندازه‌گیری‌ها
- زمان کل build با cache (`47803432623`، شامل `pluginval`): **`4m 32s`** (اولین build بدون cache: `5m 02s`)
- حجم بسته artifact فشرده (`RiseIt-Windows-x64-VST3`): **`4.10 MiB`** (`4,300,055` bytes، لینک استاتیک `/MT`)
- زمان رندر DSP (مرجع 4 bar @ 128 BPM): *(از فاز ۱ اندازه‌گیری می‌شود)*
- مصرف حافظه (peak): *(از فاز ۱ اندازه‌گیری می‌شود)*
- Sample peak spike WAV: محدودشده به `-1.5 dBFS` (`≤ -1.0 dBFS` تأیید در unit test)
- حجم state نمونه (`RSIT` v1 stub): ~76 بایت (بدون سمپل embedشده؛ embed در فاز ۲)

## تصمیم‌ها
- **تصمیم:** انتخاب `doctest v2.5.3` به‌جای `Catch2` و پین کردن وابستگی‌ها با commit SHA tarball (`AD-18`).
  - **دلیل:** سرعت کامپایل بالا روی MSVC و تکرارپذیری قطعی.
- **تصمیم:** حذف فلگ‌های منسوخ `JUCE_DISPLAY_SPLASH_SCREEN` و `JUCE_REPORT_JUCE_APP_USAGE` در JUCE 9.0.6 برای جلوگیری از هشدار کامپایلر.
- **تصمیم:** اصلاح مسیر include کتابخانه `signalsmith-stretch 1.4.0` به `<signalsmith-stretch/signalsmith-stretch.h>` مطابق ساختار نسخه `1.4.0`.

## مشکلات و ریسک‌ها
- **رفع‌شده — کرش باز شدن پلاگین در FL Studio 26 (`080ec13`):** در سازنده `RiseItAudioProcessorEditor` تابع `setSize(680, 500)` *پیش از* ساخته شدن `batchItemCards_[0..2]` فراخوانی شده بود که باعث null-pointer dereference داخل `resized()` (`0xC0000005`) می‌شد. اصلاحات انجام‌شده در `9549d47`:
  1. انتقال `setSize()` به انتهای سازنده (پس از ساخت همه کنترل‌ها) + افزودن null guard در `resized()`/`generateSpikeFiles()`/`markSpikeStale()`.
  2. ساخت `TooltipWindow` پس از کنترل‌ها (ایمنی `this` و z-order درست).
  3. حذف کاراکترهای غیر-ASCII خام (`·`, `–`, `—`) در `src/plugin/` برای جلوگیری از `CharPointer_ASCII` assert.
  4. مقاوم‌سازی `setStateInformation` در برابر overflow/داده خراب + همگام‌سازی `bars` در `timerCallback()` پس از بازیابی state.
  5. فعال‌سازی لینک استاتیک MSVC CRT (`/MT`) برای جلوگیری از ناسازگاری نسخه `msvcp140.dll`.
  6. افزودن گیت خودکار **`pluginval v1.0.4` (`--strictness-level 5`)** به CI ویندوز.
- **هشدار deprecation نسخه Node در GitHub Actions:** اکشن‌های `actions/*@v4` annotation غیرمسدودکننده Node.js 20→24 دارند.
- **یافته محیطی OneDrive Documents (برای فاز ۱/۲):** پوشه پیش‌فرض `Documents` روی سیستم کاربر توسط OneDrive همگام‌سازی می‌شود. برای پیشگیری از خطای قفل موقت حین همگام‌سازی، در فاز ۱/۲ یک retry کوتاه روی `writeFileAtomic` و امکان انتخاب مسیر محلی دلخواه در `SettingsManager` اضافه خواهد شد.
- **نتیجه Drag-out (تکی و Batch) در FL Studio 26:** تأییدشده توسط کاربر («همه چیز کار کرد»). *(دکمه‌های fallback تکی `Var #1/#2/#3` و `Reveal in Explorer` نیز برای اطمینان بیشتر در معماری حفظ می‌شوند.)*

## شرط پایان فاز
- [x] `.vst3` در CI ویندوز (`MSVC x64 Release` با `/MT`) build و تست‌های واحد `ctest` و **`pluginval v1.0.4` (سطح ۵)** پاس شوند.
- [x] build دستورالعمل تکرارپذیر داشته باشد (`docs/BUILD.md` + `tools/install-vst3.ps1`).
- [x] `RiseIt.vst3` در **FL Studio 26** (Windows 11) کاربر بدون crash load شود.
- [x] drag-in و drag-out (تکی و batch) در FL Studio 26 توسط کاربر تأیید و fallback رسمی مستند شده باشد.

## فاز بعدی
- **فاز پیشنهادی:** شروع **فاز ۱ — موتور آفلاین DSP و خروجی WAV** طبق [05-roadmap.md](../05-roadmap.md):
  - `SourceManager` (decode شامل `32-bit float` با `gainScale`، trim، waveform data)
  - `RenderEngine` (worker thread، snapshot immutable، progress، cancel)
  - پیاده‌سازی `Stretch` (`Signalsmith Stretch 1.4.0` با جبران latency/pre-roll) و `Tape` (انتگرال عددی منحنی سرعت + loop crossfade)
  - `Filter`، `Amp` و `Safety` (DC removal، micro-fades، ceiling کاهنده `≤ -1.0 dBTP` با oversampling 4×، TPDF dither با silence auto-mute)
  - افزودن retry کوتاه روی `writeFileAtomic` برای سازگاری با پوشه‌های OneDrive
  - تست‌های واحد جامع + benchmark روی منبع ۶۰ ثانیه‌ای
- **آیا اجازه شروع فاز بعد داده شده است؟** منتظر دستور شروع فاز ۱ از سوی کاربر.
