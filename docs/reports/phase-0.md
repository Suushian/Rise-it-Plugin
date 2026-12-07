# Phase 0 Report — RiseIt

## خلاصه
- **فاز:** فاز ۰ — Bootstrap، پین کردن dependencyها، CI ویندوز و spike درگ‌این/درگ‌اوت
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commitهای اصلی:** `080ec13` (`feat(bootstrap): add Phase 0 CMake/JUCE VST3 skeleton, drag spike, tests, and Windows CI`)
- **CI Run:** [#1 — `47799407572`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47799407572) — **`SUCCESS`** (`5m 02s`)
- **Pull Request (در صورت وجود):** *(پس از تأیید تست دستی FL Studio 26 یا درخواست کاربر)*
- **وضعیت کلی:** **`PARTIAL`** *(تمام مراحل build، تست واحد و تولید artifact ویندوز `RiseIt.vst3` با موفقیت **PASS** شد؛ فقط اجرای تست دستی spike در **FL Studio 26** روی سیستم ویندوز کاربر باقی مانده است)*

## محیط تست
- **محیط توسعه / واحد:** Linux x86_64 (Debian 12) / `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror`)
- **CI Build:** GitHub Actions `windows-latest` / MSVC x64 (`Release`) — Job ID `146561296195` (`2026-12-07T10:22:03Z` → `10:27:05Z`)
- **سیستم هدف کاربر:** Windows x64 + **FL Studio 26** *(در انتظار تست دستی کاربر)*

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
- **build / artifact:** **`RiseIt-Windows-x64-VST3`** (Artifact ID `16051595100`، حجم zip: **`4,005,535` بایت ≈ `3.82 MiB`**، شامل `RiseIt.vst3` و `install-vst3.ps1`، انقضا: `2027-01-06`)
  - لینک دانلود از صفحه run: `https://github.com/Suushian/Rise-it-Plugin/actions/runs/47799407572`
- **مستندات به‌روزشده:** `README.md`, `docs/decisions.md`, `docs/BUILD.md`, `docs/05-roadmap.md`, `docs/reports/phase-0.md`

## تست‌ها
| تست | محیط (CI / دستی) | نتیجه | توضیح |
|---|---|---|---|
| `riseit_tests` (`SplitMix64`, `Timing`, `ExportNaming`, `SpikeWavGenerator`, `signalsmith-stretch 1.4.0`) | Linux sandbox (`g++ 12.2.0`, `-std=c++20 -Werror`) | **PASS** | `5/5` test cases، `4070/4070` assertions، `0` warnings |
| Configure CMake (Visual Studio x64) | GitHub Actions (`windows-latest`) | **PASS** | دانلود و پیکربندی موفق تمام dependencyهای pinned |
| Build `RiseIt_VST3` + `riseit_tests` (`Release`) | GitHub Actions (`windows-latest` / MSVC x64) | **PASS** | بیلد موفق در اولین اجرا (کل job: `5m 02s`) |
| `ctest --test-dir build -C Release` (`doctest`) | GitHub Actions (`windows-latest` / MSVC x64) | **PASS** | تمام تست‌ها روی MSVC پاس شدند |
| Stage & Upload artifact `RiseIt-Windows-x64-VST3` | GitHub Actions (`windows-latest`) | **PASS** | `4,005,535` بایت (`RiseIt.vst3` + `install-vst3.ps1`) |
| Scan/Load، pass-through، BPM sync، drag-in و drag-out تکی/batch در **FL Studio 26** | دستی (ویندوز کاربر) | **PENDING** | چک‌لیست در `docs/BUILD.md` |

## اعداد و اندازه‌گیری‌ها
- زمان کل build اول CI ویندوز (بدون cache قبلی): **`5m 02s`** (تولید `RiseIt.vst3` + `riseit_tests` + `ctest` + آپلود artifact)
- حجم بسته artifact فشرده (`RiseIt-Windows-x64-VST3`): **`3.82 MiB`** (`4,005,535` bytes)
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
- **هشدار deprecation نسخه Node در GitHub Actions:** اکشن‌های `actions/checkout@v4`, `actions/cache@v4`, `actions/upload-artifact@v4` annotation غیرمسدودکننده Node.js 20→24 دارند (در آینده قابل ارتقا به `v5`/`v6`).
- **نتیجه واقعی Drag-out (تکی و Batch) در FL Studio 26:** پس از اجرای چک‌لیست `docs/BUILD.md` توسط کاربر نهایی می‌شود؛ دکمه‌های fallback تکی (`Var #1/#2/#3`) و `Reveal in Explorer` از همین نسخه آماده تست هستند.

## شرط پایان فاز
- [x] `.vst3` در CI ویندوز (`MSVC x64 Release`) build و تست‌های واحد `ctest` پاس شوند.
- [x] build دستورالعمل تکرارپذیر داشته باشد (`docs/BUILD.md` + `tools/install-vst3.ps1`).
- [ ] `RiseIt.vst3` در **FL Studio 26** کاربر load شود.
- [ ] drag-out (تکی و batch) و drag-in در FL Studio 26 تأیید یا fallback رسمی مستند شود.

## فاز بعدی
- **کارهای باقی‌مانده برای بستن فاز ۰:**
  1. دانلود `RiseIt-Windows-x64-VST3` از [اجرای CI #47799407572](https://github.com/Suushian/Rise-it-Plugin/actions/runs/47799407572) و نصب با `install-vst3.ps1`.
  2. اجرای چک‌لیست `docs/BUILD.md` در **FL Studio 26** و ارسال خروجی `Copy Spike Log`.
  3. ثبت نتیجه قطعی drag-out در همین گزارش و شروع **فاز ۱** (موتور DSP آفلاین).
- **آیا اجازه شروع فاز بعد داده شده است؟** خیر — منتظر نتیجه تست FL Studio 26 (یا دستور صریح کاربر برای شروع فاز ۱).
