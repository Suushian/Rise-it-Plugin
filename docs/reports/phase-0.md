# Phase 0 Report — RiseIt

## خلاصه
- **فاز:** فاز ۰ — Bootstrap، پین کردن dependencyها، CI ویندوز و spike درگ‌این/درگ‌اوت
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commitهای اصلی:** *(پس از push ثبت می‌شود)*
- **Pull Request (در صورت وجود):** *(ندارد)*
- **وضعیت کلی:** **`PARTIAL`** *(کد اسکلت VST3 و تست‌های واحد C++20 آماده و محلی PASS شده‌اند؛ تغییر ریپو به `Private`، build ویندوز CI و تست دستی در FL Studio 26 باقی مانده است)*

## محیط تست
- **محیط توسعه / واحد:** Linux x86_64 (Debian 12) / `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror`)
- **CI Build:** GitHub Actions `windows-latest` / MSVC x64 (`.github/workflows/windows-build.yml` — در انتظار push)
- **سیستم هدف کاربر:** Windows x64 + **FL Studio 26** *(در انتظار تست دستی کاربر)*

## کارهای انجام‌شده
- ایجاد `.gitignore` مناسب برای پروژه C++/CMake/JUCE (جلوگیری از commit شدن artifactها و سمپل‌های محلی).
- تنظیم `CMakeLists.txt` (`CMake 3.24+`, `C++20`, `LANGUAGES C CXX`) با سه بخش مجزا:
  - `riseit_common` (کتابخانه خالص C++20 بدون وابستگی به JUCE)
  - `RiseIt` (هدف VST3 + گزینه `RISEIT_BUILD_STANDALONE`، نقش `Effect` با `Fx Tools` و audio pass-through)
  - `riseit_tests` (تست واحد `doctest` با گزینه مستقل بدون JUCE برای اجرای سریع روی لینوکس)
- پین کردن کامل وابستگی‌ها در `cmake/Dependencies.cmake` با URL آرشیو **commit SHA تغییرناپذیر** (`AD-18`):
  - `JUCE 9.0.6` (`654bdbc7a9db0dae90849b44abe91f339e9f0768`)
  - `signalsmith-stretch 1.4.0` (`a670068d9aeb64913331d5cc29337b19a457a7df`)
  - `signalsmith-linear 0.6.4` (`de55e6a50ffcf6f8f43f649692d94691c7025151`)
  - `doctest v2.5.3` (`2d0a9359a60c51affe2a9bebb1be1dca47868151`)
- پیاده‌سازی ماژول‌های پایه در `src/common/`:
  - `RiseItConfig.h` (ثابت‌های محصول `RiseIt`، هدر باینری `RSIT` v1، محدودیت ۶۰s / ۵۰MB، سقف `-1.0 dBTP`)
  - `DeterministicRng.h` (`SplitMix64` مستقل از کامپایلر/پلتفرم؛ `AD-15`)
  - `Timing.h` (محاسبه طول بر حسب bar/BPM، تفاوت `Cut`/`Ring`، سقف crossfade stutter `≤ 25%`، ضریب سرعت Tape)
  - `ExportNaming.h/.cpp` (فرمت `RiseIt_<bars>bar_<bpm>bpm_<Mode>_v<NN>_seed<SSS>.wav`، نسخه‌گذاری بدون overwrite `vNN` برای تکی و batch، نوشتن atomic با `.tmp.<hex>` و `rename`؛ `AD-03`)
  - `SpikeWavGenerator.h/.cpp` (تولیدکننده و encoder WAV استریو 24-bit PCM ساختگی و click-free با micro-fade `5 ms` و ceiling ایمن `-1.5 dBFS` برای spike درگ تکی و batch سه‌تایی)
- پیاده‌سازی اسکلت JUCE 9.0.6 VST3 در `src/plugin/`:
  - `PluginProcessor.h/.cpp`: pass-through تمیز استریو/مونو، خواندن `AudioPlayHead` صرفاً در `processBlock` با `std::atomic`، و stub کانتینر باینری `RSIT` v1 برای تست save/load `.flp`.
  - `PluginEditor.h/.cpp`: رابط مینیمال تیره و تماماً انگلیسی (`AD-11`) شامل:
    - spike **drag-in** از Windows Explorer (`FileDragAndDropTarget`) + دکمه `Browse...` غیرمسدودکننده (`launchAsync`) با نمایش متادیتا و هشدار سقف ۶۰s / ۵۰MB
    - انتخاب طول `1 / 2 / 4 bars` + تولید atomic فایل‌های spike در `Documents\RiseIt\Exports\Phase0Spike`
    - spike **drag-out تکی** (`Drag 1 WAV to Playlist`, `canMoveFiles = false`)
    - spike **drag-out چندتایی / Batch** (`Drag 3 WAVs to Playlist (Batch)`) + دکمه‌های fallback تکی (`Drag Var #1/#2/#3`)
    - دکمه fallback `Reveal in Explorer` و دکمه `Copy Spike Log`
    - قفل شدن خودکار دکمه‌های Drag در حالت `Stale` پس از تغییر BPM یا تعداد bar (`AD-12`)
- ایجاد workflow ساخت خودکار ویندوز `.github/workflows/windows-build.yml` (`windows-latest` + MSVC x64) با path-filter و `workflow_dispatch` جهت صرفه‌جویی در دقیقه‌های ریپوی Private (`AD-13`).
- ایجاد اسکریپت نصب ویندوز `tools/install-vst3.ps1` و راهنمای build/تست `docs/BUILD.md`.
- ثبت تصمیم `AD-18` در `docs/decisions.md`.

## خروجی‌ها
- **فایل‌ها/ماژول‌ها:** `.gitignore`, `CMakeLists.txt`, `cmake/Dependencies.cmake`, `src/common/*`, `src/plugin/*`, `tests/test_common.cpp`, `.github/workflows/windows-build.yml`, `tools/install-vst3.ps1`, `docs/BUILD.md`
- **build / artifact:** *(پس از اجرای GitHub Actions ثبت می‌شود)*
- **مستندات به‌روزشده:** `README.md`, `docs/decisions.md`, `docs/BUILD.md`, `docs/reports/phase-0.md`

## تست‌ها
| تست | محیط (CI / دستی) | نتیجه | توضیح |
|---|---|---|---|
| `riseit_tests` (`SplitMix64`, `Timing`, `ExportNaming`, `SpikeWavGenerator`, `signalsmith-stretch 1.4.0`) | Linux sandbox (`g++ 12.2.0`, `-std=c++20 -Werror`) | **PASS** | `5/5` test cases، `4070/4070` assertions، بدون warning |
| اعتبارسنجی URL آرشیوهای pinned (`JUCE 9.0.6`, `signalsmith-*`, `doctest v2.5.3`) | Linux sandbox (`curl`) | **PASS** | دانلود/redirect تأیید شد |
| اعتبارسنجی لینک‌های نسبی Markdown | Linux sandbox (`python3`) | **PASS** | بدون لینک شکسته |
| ساخت `RiseIt_VST3` + `riseit_tests` روی MSVC x64 | GitHub Actions (`windows-latest`) | **PENDING** | در انتظار push |
| تغییر ریپو به `Private` | GitHub API (`gh repo edit`) | **BLOCKED (403)** | توکن integration دسترسی تغییر visibility ندارد؛ نیازمند تغییر توسط مالک ریپو |
| Scan/Load، pass-through، BPM sync، drag-in و drag-out تکی/batch در FL Studio 26 | دستی (ویندوز کاربر) | **PENDING** | پس از دانلود artifact `.vst3` |

## اعداد و اندازه‌گیری‌ها
- زمان رندر (مرجع 4 bar @ 128 BPM): *(از فاز ۱ اندازه‌گیری می‌شود)*
- مصرف حافظه (peak): *(از فاز ۱ اندازه‌گیری می‌شود)*
- Sample peak (`dBFS`) / True peak (`dBTP`, 4× OS): spike WAV محدودشده به `-1.5 dBFS` (`≤ -1.0 dBFS` تأیید در unit test)
- حجم state نمونه (باینری `RSIT` v1 stub): ~76 بایت (بدون سمپل embedشده؛ embed سمپل در فاز ۲)
- تعداد سناریوهای پاس‌شده (از ۳۰): *(مربوط به فاز ۳)*
- مشکلات عملکردی یا artifactها: *(یافت نشد)*

## تصمیم‌ها
- **تصمیم:** انتخاب `doctest v2.5.3` به‌جای `Catch2` و پین کردن وابستگی‌ها با commit SHA tarball (`AD-18`).
  - **دلیل:** سرعت کامپایل بالا روی MSVC (صرفه‌جویی در دقیقه CI ریپوی Private) و تکرارپذیری قطعی.
  - **جایگزین‌های ردشده:** `Catch2 v3.16.1` (زمان کامپایل سنگین‌تر)، `git clone` روی تگ‌های قابل‌تغییر.
- **تصمیم:** حذف فلگ‌های منسوخ `JUCE_DISPLAY_SPLASH_SCREEN` و `JUCE_REPORT_JUCE_APP_USAGE` در JUCE 9.0.6.
  - **دلیل:** JUCE 9.0.6 روی `JUCE_DISPLAY_SPLASH_SCREEN` هشدار کامپایلر صادر می‌کند.
- **تصمیم:** اصلاح مسیر include کتابخانه `signalsmith-stretch 1.4.0` به `<signalsmith-stretch/signalsmith-stretch.h>`.
  - **دلیل:** ساختار واقعی پوشه `include/` در نسخه `1.4.0` که حین کامپایل محلی شناسایی و رفع شد.

## مشکلات و ریسک‌ها
- **دسترسی تغییر visibility ریپو (`HTTP 403`):** دستور `gh repo edit --visibility private` با خطای `Resource not accessible by integration` رد شد؛ مالک ریپو باید از `Settings → General → Danger Zone` در GitHub آن را `Private` کند.
- **تست Drag-out چندتایی (Batch) در FL Studio 26:** هنوز روی سیستم واقعی تست نشده؛ در صورت عدم پذیرش multi-file drop، دکمه‌های fallback تکی `Var #1/#2/#3` و `Reveal in Explorer` از همین فاز آماده تست هستند.

## شرط پایان فاز
- [ ] ریپو در وضعیت `Private` قرار گرفته و تصمیم استفاده شخصی JUCE رعایت شده باشد.
- [ ] `.vst3` در CI ویندوز build و در **FL Studio 26** کاربر load شود.
- [ ] drag-out (تکی و batch) تأیید شود یا fallback رسمی مستند شود.
- [x] build دستورالعمل تکرارپذیر داشته باشد (`docs/BUILD.md` + `tools/install-vst3.ps1`).

## فاز بعدی
- **کارهای پیشنهادی (تکمیل فاز ۰ پیش از فاز ۱):**
  1. تغییر ریپو به `Private` در GitHub و push + اجرای CI ویندوز.
  2. نصب artifact `RiseIt.vst3` و اجرای چک‌لیست `docs/BUILD.md` در **FL Studio 26** + ارسال خروجی `Copy Spike Log`.
  3. ثبت نتیجه قطعی drag-out تکی/batch و بستن فاز ۰؛ سپس ورود به **فاز ۱** (هسته DSP آفلاین).
- **نیازمندی‌های کاربر:** Private کردن ریپو در GitHub Settings + اجرای تست دستی در FL Studio 26.
- **آیا اجازه شروع فاز بعد داده شده است؟** خیر — تا تکمیل شرط‌های پایان فاز ۰، فاز ۱ شروع نمی‌شود.
