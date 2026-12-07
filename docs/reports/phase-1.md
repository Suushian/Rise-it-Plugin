# Phase 1 Report — RiseIt

## خلاصه
- **فاز:** فاز ۱ — موتور DSP آفلاین و خروجی WAV (`riseit_dsp`)
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commitهای اصلی:**
  - `bbacfce` — پیاده‌سازی کامل `riseit_dsp` (C++20 خالص مستقل از JUCE)، مقاوم‌سازی `writeFileAtomic` برای OneDrive/AV، مجموعه تست `tests/test_dsp.cpp`، ابزار بنچمارک `tools/riseit_bench.cpp`، اتصال به `CMakeLists.txt` و اجرای خودکار بنچمارک در CI ویندوز.
- **Pull Request:** *(هنوز باز نشده — در صورت تأیید کاربر برای merge به `main` باز خواهد شد)*
- **وضعیت کلی:** **`PASS`**

> یادداشت: این فاز روی هسته DSP آفلاین و مستقل از UI تمرکز دارد؛ بنابراین ظاهر VST3 نسبت به فاز ۰ تغییر داده نشده و اتصال کامل `riseit_dsp` به UI/State/Preview در **فاز ۲** انجام می‌شود. همچنین هر دو CI پس از merge PR #2 (`#47808299174` روی `main` و `#47808267083` روی PR) با موفقیت کامل (`success`) پایان یافتند.

## محیط تست
- **محیط توسعه / تست واحد (Linux):** Debian 12 x86_64، `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror`)، `2 vCPU Intel Xeon @ 2.60 GHz`، `3.8 GiB RAM`.
- **CI Build (Windows):** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`)، Run **`#47811470308`** (Job `146602668543`، زمان کل `4m46s`).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6`، `signalsmith-stretch 1.4.0`، `signalsmith-linear 0.6.4`، `doctest v2.5.3` (`AD-18`).
- **سیستم هدف کاربر:** Windows 11 x64 + FL Studio 26 *(در فاز ۱ تست دستی جدید FL لازم نیست؛ اتصال UI و workflow واقعی در فاز ۲ تحویل می‌شود)*.

## کارهای انجام‌شده
- **مقاوم‌سازی `writeFileAtomic` در `src/common/ExportNaming.cpp`:** افزودن retry/backoff کران‌دار (تا ۶ تلاش با تأخیر `{15, 30, 50, 80, 120}` ms) برای خطاهای گذرای قفل/دسترسی فایل روی پوشه‌های همگام‌سازی‌شده با OneDrive یا اسکنرهای AV ویندوز (`permission_denied`، `device_or_resource_busy`، `resource_unavailable_try_again` و کدهای Win32 `5`, `32`, `33`) همراه با حفظ قانون اکید عدم overwrite هنگام `!allowOverwrite` و رفع یک warning `-Wsign-conversion`.
- **پایه بافر، منحنی‌ها، پارامترها و fixtureها (`src/dsp/`):**
  - `AudioBuffer.h`: بافر استریوی planar `float32` با متریک‌های `maxAbsPeak`, `peakDbfs`, `allFinite`, `isSilent`, `rms`, `monoCorrelation`, `meanDcOffset`.
  - `Curves.h`: منحنی‌های `Linear`, `Exponential`, `SCurve` با `bend ∈ [-1, +1]`، نقاط ابتدایی/انتهایی دقیق (`0.0`/`1.0`)، یکنوایی کامل، و `evaluateLane` / `evaluateLogLane`.
  - `DspParams.h`: snapshot تغییرناپذیر `RenderParams` هم‌راستا با schema v1، تابع `sanitized()` ضد `NaN`/`Inf`، محاسبه `effectivePitchEndSemitones()` و `makeBatchVariation()` قطعی برای `1 / 3 / 5` واریاسیون (`AD-17`).
  - `Fixtures.h`: fixtureهای صوتی ساختگی و آزاد از لایسنس (`makeSilence`, `makeSine`, `makeHarmonicPad`, `makePercussiveLoop`, `makeImpulsePulse`, `makeNoise`, `makeDcBiasedSine`, `makeOutOfPhaseStereo`).
- **ماژول `SourceManager.{h,cpp}`:** decoder خالص C++20 برای WAV (`PCM 8/16/24/32` LE، `IEEE float 32/64` LE، `WAVE_FORMAT_EXTENSIBLE 0xFFFE`) و AIFF/AIFC (`PCM 8/16/24/32` BE/LE `NONE`/`sowt`، `fl32` BE و sample rate 80-bit IEEE extended)، اعمال سقف `60 s / 50 MB`، نگهداری بدون clip و محاسبه `gainScale ≥ 1.0` برای فایل‌های `32-bit float` بالای `0 dBFS` (`AD-05`)، `loadFromBuffer` (برای اتصال به `AudioFormatManager` در فاز ۲ برای FLAC/MP3)، `extractRegion`، `resampleTo` (Catmull-Rom 4-point) و `computeWaveformPeaks`.
- **ماژول `LoopExtender.{h,cpp}`:** حذف DC (حذف میانگین + فیلتر 1-pole `~10 Hz` در `double` بدون دست‌کاری سکوت) و `loopExtendWithCrossfade` با crossfade توان-برابر (equal-power) و سقف خودکار `≤ 25%` طول منبع.
- **ماژول `StretchPitch.{h,cpp}`:**
  - `renderStretchMode`: یکپارچه‌سازی `Signalsmith Stretch 1.4.0` (`AD-06`) با `seek(in, inLat, 1.0)`، پردازش بلوکی `256` نمونه‌ای همراه با `setTransposeSemitones`، `flush(out, outLat)` و حذف دقیق `outLat` نمونه pre-roll — نتیجه روی پالس impulse: **انحراف دقیقاً `0` نمونه (`delta = 0`, peak در فریم `24000/24000`, دامنه دقیق `0.8`)**.
  - `computeTapeRequiredSourceFrames` و `renderTapeMode`: انتگرال ذوزنقه‌ای `double` از منحنی سرعت `∫ 2^(st/12) dt` (+ حاشیه ایمنی `+16` نمونه)، نمونه‌برداری حلقوی **zero-copy** معادل sample-exact با `loopExtendWithCrossfade` (حذف تخصیص ده‌ها مگابایت حافظه اضافه در `+24 st` و `16 bar`) و درون‌یابی 4-نقطه‌ای Catmull-Rom.
- **ماژول `FilterLane.{h,cpp}`:** فیلتر سری HP + LP از نوع Cytomic Zero-Delay-Feedback SVF با دقت `double`، پایدار تحت مدولاسیون سریع، رزونانس محدود به `≤ 0.88` با جبران بهره `1 / (1 + 0.35 * res)`، نگاشت لگاریتمی فرکانس با ماکرو `filterAmount * intensity` و bypass نرم.
- **ماژول `AmpLane.{h,cpp}`:** منحنی fade-in دامنه و Dry Gate دقیق روی bar line (`AD-10`) با raised-cosine fade-out و zero-padding بخش `tailFrames` در حالت `EndBehavior::Ring`.
- **ماژول `Safety.{h,cpp}`:**
  - تخمین‌گر 4× oversampled true peak (`measureTruePeak4x`) با فیلتر polyphase FIR ۴۸ تپ (۱۲ تپ در هر فاز، Kaiser-windowed sinc با `β = 7.0`، بهره DC یکای دقیق).
  - لیمیتر استریو-لینک lookahead (`1.5 ms` پنجره ماکزیمم با الگوریتم `O(N)` monotonic deque، release `50 ms`) **صرفاً کاهنده** (بدون هیچ نرمال‌سازی افزایشی روی سیگنال آرام یا سکوت) + trim نهایی دقیق بر اساس 4× true peak تا تضمین `samplePeak ≤ -1.0 dBFS` و `truePeak4x ≤ -1.0 dBTP`.
  - حفظ کامل سکوت انتهایی (`Ring` بدون Space) تا حالت فیلتر DC blocker به داخل tail صفر نشت نکند (`0.0f` دقیق).
  - انکودر `encodeStereoWav24Dithered`: WAV استریوی 24-bit با TPDF dither قطعی (`SplitMix64`، `AD-15`) و **silence auto-mute** (خروجی PCM کاملاً صفر روی سکوت).
- **ماژول `RenderEngine.{h,cpp}`:** تابع سنکرون `renderOffline` و کلاس worker thread آسنکرون `RenderEngine` (`submit`, `cancel`, `cancelAll`, `isBusy`, `waitForIdle`) با `jobId` یکنوا، snapshot تغییرناپذیر، لغو خودکار job قبلی، پاک‌سازی خروجی‌های ناتمام در صورت cancel وسط batch، پشتیبانی `batchCount ∈ {1, 3, 5}` و نوشتن atomic با `allocateUniqueBatchVersion` (نسخه‌گذاری `vNN` بدون overwrite).
- **تست‌ها، بنچمارک و CI:** افزودن `tests/test_dsp.cpp` (۱۲ `TEST_CASE` جدید روی پایه ۵ `TEST_CASE` قبلی)، `tools/riseit_bench.cpp` (با گزارش `getrusage` در Linux و `GetProcessMemoryInfo` در Windows)، هدف‌های `riseit_dsp` و `riseit_bench` در `CMakeLists.txt` و اجرای خودکار `riseit_tests` و `riseit_bench` همراه با annotation خلاصه در `.github/workflows/windows-build.yml`.

## خروجی‌ها
- **فایل‌ها / ماژول‌های جدید و ویرایش‌شده:**
  - `src/dsp/{AudioBuffer,Curves,DspParams,Fixtures}.h`
  - `src/dsp/{SourceManager,LoopExtender,StretchPitch,FilterLane,AmpLane,Safety,RenderEngine}.{h,cpp}`
  - `src/common/ExportNaming.cpp` (retry/backoff برای قفل‌های گذرای OneDrive/AV)
  - `tests/test_dsp.cpp`
  - `tools/riseit_bench.cpp`
  - `CMakeLists.txt` و `.github/workflows/windows-build.yml`
- **Build / Artifact (CI Run `#47811470308`):**
  - Artifact: **`RiseIt-Windows-x64-VST3`** — ID **`16055769382`** (`4,300,487` بایت ≈ `4.10 MiB`، static `/MT`، شامل `RiseIt.vst3`، `install-vst3.ps1` و `pluginval-report.txt`، انقضا `2027-01-06T11:39:20Z`).
- **مستندات به‌روزشده:** `docs/reports/phase-1.md`، `docs/05-roadmap.md`، `README.md`.

## تست‌ها
| تست | محیط | نتیجه | توضیح |
|---|---|---|---|
| `riseit_tests` (`test_common` + `test_dsp`) | Linux `g++ 12.2.0` (`-O2 -Werror -Wshadow -Wsign-conversion`) | **PASS** | `17 / 17` test case، **`8830 / 8830`** assertion، **0 warning** |
| `riseit_tests` (`Release` x64) | GitHub Actions `windows-latest` / MSVC `/W4` (`#47811470308`) | **PASS** | `17 / 17` test case، **`8830 / 8830`** assertion |
| Impulse latency alignment (`Signalsmith Stretch 1.4.0`) | Linux probe + `test_dsp` (Linux & Windows) | **PASS** | هدف فریم `24000`، قله واقعی فریم `24000` (**`delta = 0`**، دامنه `0.80`) |
| `riseit_bench` (۱۲ سناریو شامل `60 s` و `+24 st` و hot limiter) | Linux GCC & Windows MSVC CI (`#47811470308`) | **PASS** | هر ۱۲ سناریو پاس؛ مقادیر `Peak(dBFS)` و `TP(dBTP)` بین Linux و Windows **تا صدم دسی‌بل یکسان** |
| `RiseIt_VST3` build (`/MT` Release) | Windows MSVC CI (`#47811470308`) | **PASS** | لینک موفق با `riseit_dsp` و `signalsmith-stretch` |
| `pluginval v1.0.4` (سطح سخت‌گیری ۵) | Windows MSVC CI (`#47811470308`) | **PASS** | پاس کامل: `Audio processing`, `Plugin state`, `Automation`, `Editor Automation`, `Automatable Parameters`, `vst3 validator`, bus layout |

## اعداد و اندازه‌گیری‌ها
### جدول بنچمارک مقایسه‌ای (Linux GCC 12.2.0 در برابر Windows MSVC x64 CI `#47811470308`)
| سناریو | طول خروجی (s) | Linux زمان (ms) | Linux نسبت RT | Win زمان (ms) | Win نسبت RT | Peak (dBFS) | 4× True Peak (dBTP) | Win RSS (MB) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `1s src \| 1 bar @ 174 \| Stretch \| 44.1k \| +12st` | 1.38 | 46.8 | 29.5× | 41.3 | 33.4× | -6.99 | -6.99 | 34.6 |
| **`1s src \| 4 bar @ 128 \| Stretch \| 48.0k \| +12st`** | **7.50** | **237.7** | **31.6×** | **271.9** | **27.6×** | **-5.63** | **-5.63** | **41.6** |
| `1s src \| 4 bar @ 128 \| Tape \| 48.0k \| +12st` | 7.50 | 115.8 | 64.8× | 112.1 | 66.9× | -5.28 | -5.28 | 41.6 |
| `10s src \| 4 bar @ 128 \| Stretch \| 48.0k \| +12st (Ring)` | 9.00 | 255.0 | 35.3× | 219.7 | 41.0× | -6.03 | -6.03 | 44.9 |
| `10s src \| 4 bar @ 128 \| Tape \| 44.1k \| +24st` | 7.50 | 119.5 | 62.8× | 112.2 | 66.8× | -5.02 | -5.02 | 44.9 |
| `10s src \| 16 bar @ 128 \| Stretch \| 48.0k \| +12st` | 30.00 | 975.0 | 30.8× | 878.9 | 34.1× | -5.43 | -5.42 | 69.6 |
| `10s src \| 16 bar @ 128 \| Tape \| 48.0k \| +24st` | 30.00 | 491.5 | 61.0× | 533.0 | 56.3× | -4.65 | -4.65 | 69.6 |
| **`60s src \| 4 bar @ 128 \| Stretch \| 48.0k \| +12st`** | **7.50** | **286.8** | **26.1×** | **300.2** | **25.0×** | **-6.03** | **-6.03** | **69.6** |
| `60s src \| 4 bar @ 128 \| Tape \| 48.0k \| +12st` | 7.50 | 153.6 | 48.8× | 164.1 | 45.7× | -4.74 | -4.73 | 69.6 |
| `60s src \| 16 bar @ 70 \| Stretch \| 48.0k \| +12st` | 54.86 | 1758.8 | 31.2× | 1920.4 | 28.6× | -4.43 | -4.43 | 115.2 |
| `60s src \| 16 bar @ 70 \| Tape \| 48.0k \| +24st` | 54.86 | 879.7 | 62.4× | 826.0 | 66.4× | -4.59 | -4.59 | 115.2 |
| `4s hot (+6 dBFS) \| 4 bar @ 128 \| Stretch \| 48.0k \| limit` | 7.50 | 256.4 | 29.2× | 217.8 | 34.4× | **-1.07** | **-1.06** | 115.2 |

- **زمان رندر مرجع (`4 bar @ 128 BPM @ 48 kHz`, Stretch):** `237.7–286.8 ms` در Linux و **`271.9–300.2 ms` در Windows** (معیار `NFR-01`: `< 5000 ms` — حدود **۱۷ تا ۲۱ برابر سریع‌تر از سقف**).
- **مصرف حافظه (Peak RSS / Working Set):** `114.3 MB` در Linux و **`115.2 MB` در Windows** حتی با نگه‌داری هم‌زمان هر ۴ منبع (`1s + 10s + 60s + 4s hot` stereo 48 kHz) در حافظه و رندر `54.86 s` (معیار `NFR-07`: `< 300 MB`).
- **Sample peak / 4× True peak:** روی سناریوی hot (`+6 dBFS` ورودی با `level = 2.0`): **`-1.07 dBFS` / `-1.06 dBTP`** (`≤ -1.0 dBTP` رعایت‌شده). روی تمام ۱۱ سناریوی غیر-hot هیچ افزایش بهره انجام نشده است.
- **حجم state نمونه (باینری FLAC):** مربوط به فاز ۲ (`RSIT` v1 با payload واقعی FLAC).
- **تعداد سناریوهای ماتریس ۳۰تایی:** مربوط به فاز ۳.
- **دو اشکال کشف‌شده و رفع‌شده در جریان تست اولیه:**
  1. در `AmpLane.cpp` حالت `Cut` نمونه انتهایی را قبل از `Safety` دقیقاً صفر نمی‌کرد (`-0.028782`) → fade-out raised-cosine انتهایی در `AmpLane` برای هر دو حالت `Cut` و `Ring` اعمال شد.
  2. در حالت `Ring` بدون Space، اجرای `removeDcOffset` روی کل بافر باعث نشت `-92.5 dBFS` (`2.38e-5`) از state فیلتر 10 Hz به داخل tail صفر می‌شد → در `Safety.cpp` حذف DC به بازه فعال غیرصفر (`[0 .. activeEnd)`) محدود شد تا tailهای واقعاً خاموش (`Space = 0%`) کاملاً `0.0f` بمانند و dither روی آن‌ها auto-mute شود.

## تصمیم‌ها
- **تصمیم ۱ — نمونه‌برداری حلقوی zero-copy در حالت `Tape`:** به‌جای ساخت بافر پیش‌توسعه‌یافته چندده‌مگابایتی در سرعت‌های بالا (`+24 st` در `16 bar @ 70 BPM` تا `~84 MB`)، تابع `sampleLoopedEqualPower` معادل sample-exact با `loopExtendWithCrossfade` بدون تخصیص اضافه پیاده شد و تابع `computeTapeRequiredSourceFrames` نیز برای اعتبارسنجی انتگرال سرعت حفظ گردید.
  - *دلیل:* حفظ حاشیه امن حافظه زیر `300 MB` (`NFR-07`) و بهبود cache locality.
- **تصمیم ۲ — اجرای `riseit_bench` در CI ویندوز:** هدف `riseit_bench` در workflow ویندوز فعال شد تا در کنار تست‌های واحد، اعداد واقعی عملکرد و حافظه روی MSVC x64 در هر تغییر ثبت شود (~۵ ثانیه هزینه اضافی).
- **تصمیم ۳ — نگهداری `riseit_dsp` کاملاً مستقل از JUCE:** `SourceManager` برای WAV/AIFF به صورت C++20 خالص پیاده شده و برای فرمت‌های اختیاری (FLAC/MP3) ورودی `loadFromBuffer` دارد تا در فاز ۲ به `juce::AudioFormatManager` متصل شود.

## مشکلات، محدودیت‌های شناخته‌شده و ریسک‌ها
- **ماژول‌های فاز ۳ هنوز اضافه نشده‌اند:** `Stutter`, `Space` (reverb/delay), `Width` (M/S + Side HPF `<120 Hz`), `Noise layer` و ۱۰+ preset طبق نقشه راه در فاز ۳ پیاده می‌شوند؛ در حال حاضر حالت `Ring` یک tail خشکِ صفرشده تولید می‌کند.
- **Resampler:** `SourceManager::resampleTo` از درون‌یابی 4-نقطه‌ای Catmull-Rom استفاده می‌کند که برای تبدیل‌های معمول `44.1 ↔ 48 kHz` بسیار سریع و دقیق است؛ برای downsampleهای شدید (`192 → 44.1 kHz`) با محتوای فرکانس‌بالای سنگین ممکن است نیاز به فیلتر anti-aliasing در فازهای بعدی باشد (ارزیابی در تست شنیداری فاز ۳).
- **هشدار غیرمسدودکننده GitHub Actions:** deprecation مربوط به Node.js 20 در `actions/{checkout,cache,upload-artifact}@v4` (اجراشده روی Node.js 24 توسط GitHub؛ در فرصت مناسب قابل ارتقا).
- **هشدارهای پوشه Export روی OneDrive:** لایه retry در `writeFileAtomic` اضافه شد؛ در فاز ۲ امکان انتخاب مسیر محلی دلخواه در `SettingsManager` (`%APPDATA%/RiseIt/settings.json`) اضافه خواهد شد.

## شرط پایان فاز
- [x] یک سمپل ورودی به riser چهار bar دقیق روی bar line (`360,000` فریم برای `4 bar @ 128 BPM @ 48 kHz`) تبدیل و WAV 24-bit معتبر و قطعی تولید شود.
- [x] `SourceManager` با پشتیبانی `32-bit float` و `gainScale`، trim، resample، سقف `60 s / 50 MB` و waveform data پیاده و تست شود.
- [x] `RenderEngine` با worker thread، snapshot تغییرناپذیر، progress، cancel بدون فایل `.tmp.` باقی‌مانده و batch (`1/3/5`) + `vNN` پیاده و تست شود.
- [x] `Stretch` (جبران latency با `delta = 0`)، `Tape` (انتگرال `+24 st` / `-24 st`)، `Filter` (Cytomic ZDF SVF)، `Amp` + `Dry Gate` (`AD-10`) و `Safety` (4× true-peak کاهنده `≤ -1.0 dBTP` + TPDF dither با silence auto-mute) پیاده و تست شوند.
- [x] تست‌های واحد روی هر دو محیط **Linux GCC** و **Windows MSVC CI** پاس شوند (`17/17`، `8830/8830` assertion) و `pluginval v1.0.4` سطح ۵ سبز باشد.
- [x] benchmark اولیه شامل منبع **۶۰ ثانیه‌ای** روی Linux و Windows ثبت شود (`~272–300 ms` و `115.2 MB`).
- [x] گزارش `docs/reports/phase-1.md` ثبت شود.

## فاز بعدی
- **فاز ۲ — اتصال VST3 و workflow حداقلی قابل استفاده در FL Studio 26:**
  - پیاده‌سازی state باینری `RSIT` v1 با FLAC واقعی + `gainScale` برای `32-bit float` (`AD-05`).
  - پیاده‌سازی `SettingsManager` (`%APPDATA%/RiseIt/settings.json`) با امکان انتخاب پوشه Export محلی (برای اجتناب از قفل‌های OneDrive در صورت تمایل).
  - اتصال `riseit_dsp` (`SourceManager` + `RenderEngine`) به `PluginProcessor` و `PluginEditor` با UI مینیمال انگلیسی (`AD-11`): drop/browse، waveform با region markers، `Bars`/`BPM`/`Mode`/`End`، ماکروهای اصلی، progress و cancel.
  - پخش **Preview** lock-free برای منبع خام (`Loaded`/`Stale`) و خروجی رندرشده (`Ready`) + غیرفعال‌سازی `Drag` در حالت `Stale` (`AD-12`).
  - تولید `.vst3` جدید از CI ویندوز برای تست دستی save/load پروژه `.flp` و جریان کامل در FL Studio 26.
- **نیازمندی‌های کاربر:** تأیید برای merge فاز ۱ (در صورت تمایل) و اجازه شروع **فاز ۲**.
- **آیا اجازه شروع فاز بعد داده شده است؟** خیر — منتظر تأیید کاربر.
