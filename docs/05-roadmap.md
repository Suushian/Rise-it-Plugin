# 05 — Roadmap / Phase Plan

> **وضعیت فعلی:** **تمامی فازها (فاز ۰ تا فاز ۵) تکمیل و با وضعیت `PASS` بسته شدند — `RiseIt v1.0.0 (by SUSHIAN)` نهایی شد** (رک. [reports/phase-0.md](reports/phase-0.md) تا [reports/phase-5.md](reports/phase-5.md)). پایان هر فاز گزارش جداگانه دارد.

## فاز ۰ — bootstrap، CI و spike حیاتی *(تکمیل‌شده — `PASS`)*
**هدف:** پین کردن dependencyها، راه‌اندازی build/validation خودکار ویندوز، و اثبات اینکه مسیر A (به‌ویژه drag-out تکی و batch) روی **FL Studio 26** واقعی کاربر جواب می‌دهد.

کارها:
- [x] بررسی ریپو و ثبت/بازبینی مستندات پایه در `README.md` و `docs/`.
- [x] ثبت تصمیم‌های کلیدی کاربر: نام `RiseIt`، میزبان `FL Studio 26`، سیستم `Windows 11 x64`، و حضور `Batch Variation` در v1.
- [x] انتخاب و pin کردن نسخه JUCE (`9.0.6`)، `Signalsmith Stretch` (`1.4.0`)، `Signalsmith Linear` (`0.6.4`) و فریم‌ورک تست (`doctest v2.5.3`) (`AD-18`).
- [x] ساخت اسکلت حداقلی CMake + JUCE VST3 (Effect با audio pass-through و نام محصول `RiseIt`؛ `AD-14`).
- [x] راه‌اندازی **GitHub Actions workflow (`windows-latest` + MSVC `/MT` + `pluginval v1.0.4` سطح ۵)** و build موفق artifact `.vst3` (Run `#47803432623`).
- [x] spike **drag-out** روی **Windows 11 + FL Studio 26** کاربر (تکی و batch) — تأییدشده توسط کاربر.
- [x] spike **drag-in** از Windows Explorer و `Browse...` — تأییدشده توسط کاربر.
- [x] ثبت گزارش نهایی و تصمیم‌ها در [reports/phase-0.md](reports/phase-0.md).

خروجی:
- ریپوی `Private` با docs، اسکلت CMake/VST3 و workflow ساخت ویندوز.
- گزارش `docs/reports/phase-0.md`.
- تصمیم قطعی درباره drag-out تکی و batch روی FL Studio 26.

شرط پایان:
- ریپو در وضعیت `Private` قرار گرفته و تصمیم استفاده شخصی JUCE ثبت شده باشد.
- `.vst3` در CI ویندوز build و در **FL Studio 26** کاربر load شود.
- drag-out (تکی و batch) تأیید شود یا fallback رسمی مستند شود.
- build دستورالعمل تکرارپذیر داشته باشد.

## فاز ۱ — موتور آفلاین و خروجی WAV *(تکمیل‌شده — `PASS`)*
**هدف:** ساخت هسته DSP مستقل از UI و قابل تست خودکار روی Linux و Windows.

کارها:
- [x] `SourceManager` برای decode (WAV/AIFF شامل `32-bit float` با `gainScale` و `loadFromBuffer`)، trim، resample و waveform data.
- [x] `RenderEngine` با worker thread، snapshot immutable، progress، cancel و batch (`1 / 3 / 5`).
- [x] پیاده‌سازی اولیه `Stretch` (Signalsmith با **جبران latency/pre-roll دقیق `delta = 0`**)، `Tape` (با **انتگرال عددی منحنی سرعت** و loop crossfade zero-copy)، `Filter` (Cytomic ZDF SVF)، `Amp` + `Dry Gate` (`AD-10`) و `Safety` (DC remove با حفظ سکوت انتهایی، micro-fades، ceiling کاهنده `-1.0 dBTP` با oversampling 4×، TPDF dither با silence auto-mute).
- [x] PRNG مستقل از پلتفرم (`SplitMix64` — `AD-15`).
- [x] `ExportNaming` / `writeFileAtomic`: نوشتن atomic WAV 24-bit با نسخه‌گذاری افزایشی `vNN` (بدون overwrite) و retry/backoff کران‌دار برای قفل‌های گذرای OneDrive/AV.
- [x] تست‌های واحد (`17/17` case، `8830/8830` assertion) برای طول، grid، latency compensation، انتگرال Tape در `+24 st`، true-peak، silence، click، rapid cancel و determinism روی Linux GCC و Windows MSVC CI (`#47811470308`).
- [x] benchmark اولیه روی منابع `1s / 10s / 60s` (`tools/riseit_bench.cpp` — `~272–300 ms` برای `4 bar @ 128 BPM` و `115.2 MB` peak RSS روی Windows MSVC).

خروجی:
- کتابخانه/ماژول `riseit_dsp` قابل تست (پاس‌شده روی Linux و Windows MSVC CI + `pluginval v1.0.4` سطح ۵).
- fixtureهای صوتی ساختگی/آزاد در `src/dsp/Fixtures.h`.
- گزارش [reports/phase-1.md](reports/phase-1.md) با جدول benchmark دوپلتفرمی و محدودیت‌های شناخته‌شده.

شرط پایان:
- [x] یک سمپل ورودی به riser چهار bar دقیق روی bar line تبدیل و WAV معتبر تولید شود.
- [x] تست‌های واحد پایه پاس شوند (`17/17`, `8830/8830`).
- [x] UI هنوز الزاماً کامل نیست (اتصال در فاز ۲).

## فاز ۲ — اتصال VST3 و workflow حداقلی قابل استفاده *(تکمیل‌شده — `PASS`)*
**هدف:** اولین نسخه واقعاً قابل استفاده در FL Studio.

کارها:
- [x] `PluginProcessor`: audio pass-through، خواندن `AudioPlayHead` با `std::atomic`، و **state باینری versioned** (`RSIT` v1 با FLAC 24-bit بدون Base64 + `gainScale` برای `32-bit float`؛ `AD-05`).
- [x] `SettingsManager` برای ذخیره سراسری مسیر پوشه Export (`%APPDATA%/RiseIt/settings.json`) با تشخیص مسیر OneDrive.
- [x] UI حداقلی (متن‌های انگلیسی یکدست و pure ASCII؛ `AD-11`): drop/browse، waveform، region markers قابل درگ، `Bars`/`BPM`/`Sync`/`Mode`/`End`/`Batch`، ماکروهای اصلی (`Intensity`, `Pitch`, `Filter`, `Resonance`, `Level`) و کشوی `Advanced`.
- [x] پخش **Preview** lock-free برای هر دو حالت منبع خام (`Loaded`/`Stale`) و خروجی رندرشده (`Ready`) + سوییچ سریع `Src`.
- [x] جریان `Render → Export (atomic, vNN) → Drag WAV` (تکی و Batch `3x/5x`) + `Reveal in Explorer`.
- [x] مدیریت دقیق وضعیت `Stale` (غیرفعال شدن Drag پس از تغییر پارامتر/BPM؛ `AD-12`).
- [x] تست دستی save/load پروژه `.flp` و workflow کامل روی **FL Studio 26** کاربر — تأییدشده (`PASS`).

خروجی:
- build `.vst3` قابل استفاده شخصی (CI Run `#47816093615`، Artifact ID `16058740597`، `pluginval v1.0.4` سطح ۵ `SUCCESS`).
- گزارش نهایی [reports/phase-2.md](reports/phase-2.md) (`PASS`).

شرط پایان:
- [x] سناریوی end-to-end در FL Studio 26 پاس شود.
- [x] پروژه `.flp` save/load شود و سمپل (با FLAC 24-bit + `gainScale` برای `32-bit float`) سالم بماند.
- [x] drag-out (تکی و Batch) و fallback `Reveal in Explorer` کار کنند.

## فاز ۳ — کاربردی‌سازی موزیکال و presetها *(تکمیل‌شده — `PASS`)*
**هدف:** رسیدن به معیار پوشش ۹۰٪ سناریوهای نماینده.

کارها:
- [x] `Stutter` (`StutterLane`: شتاب‌گیری پله‌ای روی grid + حالت `Moving`/`Frozen` + محافظ transient lookback + سقف crossfade `≤ 25%` در `1/64 @ 174 BPM` و `400 BPM`).
- [x] `Space` (`SpaceLane`: Hadamard FDN reverb + tempo-synced ping-pong delay)، `Width` (`WidthLane`: M/S + **Side HPF `24 dB/oct` در `120 Hz`** + گارد تطبیقی سازگاری مونو)، `Noise` (`NoiseLane`: White/Pink قطعی با فیلتر sweep اختصاصی)، و تفکیک کامل `Cut` / `Ring` نسبت به `Space` (`AD-10`).
- [x] `Intensity`، نگاشت ماکروی `Filter` به HP/LP/Resonance، و curveهای پیشرفته در کشوی ۳ردیفه `Advanced`.
- [x] **۱۲ preset کارخانه‌ای** (۱۰ مورد الزامی: `Vocal Lift`, `Lead Rise`, `Drum Roll`, `Tape Up`, `Air Wash`, `Dark Tension`, `Wide Bloom`, `Snare Build`, `Noise Climb`, `Subtle Transition` + `Hyper Tape`, `Trap Chopper`) + ذخیره/بارگذاری JSON کاربر (`%APPDATA%/RiseIt/Presets`، مهاجرت `v1 → v2`).
- [x] **Batch variation (`1 / 3 / 5` واریاسیون deterministic با `SplitMix64`) + Batch drag** (`AD-15`, `AD-17`).
- [x] اجرای تست ماتریس ۳۰ سناریو (`tests/test_phase3.cpp` + `tools/riseit_bench.cpp --matrix` — **`30/30 PASS`** روی Linux GCC و Windows MSVC CI `#47824160243`) + تست دستی کاربر در **FL Studio 26**.
- [x] اصلاح DSP و presetها پس از اجرای اول ماتریس (`24/30 → 30/30`: محافظ transient در `Drum Roll` و گارد سازگاری مونو در `WidthLane`).

خروجی:
- `PresetLibrary` با ۱۲ preset کارخانه‌ای و JSON کاربر (`schemaVersion = 2`).
- گزارش نهایی [reports/phase-3.md](reports/phase-3.md) با جدول کامل ۳۰ سناریو (`PASS` — CI Run `#47824160243`، Artifact ID `16062960035`).
- known limitations ثبت‌شده.

شرط پایان:
- [x] حداقل **۲۷ از ۳۰** سناریو پاس شوند (**`30/30 PASS`** در تست خودکار + تأیید عملی کاربر در FL Studio 26).
- [x] خروجی‌ها از نظر level (`≤ -1.0 dBTP`)، timing، mono compatibility (`corr ≥ +0.22`) و tail قابل استفاده باشند.
- [x] artifactهای کشف‌شده اصلاح و مستند شوند.

## فاز ۴ — صیقل UI/UX مینیمال و حرفه‌ای *(تکمیل‌شده — `PASS`)*
**هدف:** محصول از نظر ظاهر و تجربه استفاده به استاندارد شخصی کاربر برسد.

کارها:
- [x] بازطراحی/صیقل layout طبق [04-ux-spec.md](04-ux-spec.md) (چیدمان مداری تک‌مسیره `Center-Stage One-Flow` در `860 × 560` / بازشده `860 × 724`).
- [x] typography داخلی (`Space Grotesk` + `JetBrains Mono`، SIL OFL 1.1)، پالت WCAG 2.1 AA+/AAA، waveform دسته‌بندی‌شده (`RectangleList`)، انیمیشن‌های همگام با `VBlank` سخت‌افزاری، و drag affordance.
- [x] keyboard navigation، tooltipهای شیشه‌ای انگلیسی هم‌تم، `PopupMenu` و `TextEditor` یکپارچه، پنجره `Settings` بازطراحی‌شده، double-click reset و context menu.
- [x] افزودن **۱۰۰ preset کارخانه‌ای یکتا و متمایز** در کنار ۱۲ preset کلاسیک (مجموع **۱۱۲ preset** در ۱۳ دسته‌بندی) + مرورگر ۳ ستونه جستجوپذیر با `row culling`.
- [x] تست DPI scale (`100% / 125% / 150% / 200%`) روی ویندوز کاربر.
- [x] بازبینی همه ۷ state (`Empty`, `Loaded`, `Rendering`, `Ready`, `Stale`, `Error`, `Dragging`).
- [x] تأیید خلوت بودن سطح اول (گوی مرکزی `INTENSITY` + ۶ ماکروی پیرامونی + سوئیچ‌های compact).
- [x] تأیید نهایی کاربر در **FL Studio 26** (Windows 11 x64).

خروجی:
- UI نهایی نسخه شخصی (`v4.3`، آرتیفکت `16091179614`، CI `#47889114524`).
- گزارش [docs/reports/phase-4.md](reports/phase-4.md) با تاریخچه کامل Pass 1–7 و چک‌لیست نهایی (`PASS`).

شرط پایان:
- [x] workflow اصلی بدون راهنما قابل انجام باشد.
- [x] هیچ کنترل شکسته یا متن ناخوانا در scaleهای هدف نباشد.
- [x] ظاهر با اصول مینیمال تعیین‌شده سازگار باشد.

## فاز ۵ — پایداری، بسته‌بندی شخصی و تحویل نهایی *(تکمیل‌شده — `PASS`)*
**هدف:** نسخه قابل اتکا برای استفاده روزمره (`v1.0.0` با امضای شخصی **`SUSHIAN`**).

کارها:
- [x] تست `pluginval v1.0.4` سطح ۵ (اجرای خودکار روی CI ویندوز شامل Editor، State، Automation و Bus layouts — `SUCCESS`).
- [x] تست stress (`tests/test_phase5.cpp`): فایل‌های بزرگ (تا `60 s` / `50 MiB` + رد مرزها)، ۲۵۰ تست fuzz پارامتر، cancel/render مکرر (۲۰ job + Batch 3x اتمی)، ۱۵ چرخه `RSIT v1` save/load و استرس دو تردی `PreviewPlayer` (`41/41`، `20,380/20,380` assertion).
- [x] امضای شخصی **`SUSHIAN`** در گوشه پایین-راست UI، هدر `Settings` و `COMPANY_NAME` (با حفظ FUID `Rsit`/`Rst0`).
- [x] تست save/load و تأیید نهایی کاربر در **FL Studio 26**.
- [x] بررسی نهایی مصرف حافظه (**`115.4 MB`** `< 300 MB`) و زمان رندر (**`184.4 ms`** `Stretch` / **`111.9 ms`** `Tape` / **`283.2 ms`** `Vocal Lift` `< 5 s`).
- [x] ساخت اسکریپت‌های build/install شخصی برای ویندوز (`tools/build-windows.ps1` و `tools/install-vst3.ps1` با `-UserLocal`، `-Uninstall` و چک `FL64.exe`).
- [x] نسخه‌گذاری (`v1.0.0`)، [CHANGELOG.md](../CHANGELOG.md) و راهنمای کوتاه استفاده ([USER-GUIDE.md](USER-GUIDE.md)).
- [x] گزارش نهایی و known limitations ([docs/reports/phase-5.md](reports/phase-5.md)).

خروجی:
- VST3 build شخصی پایدار (`v1.0.0`، CI `#48028847790`، آرتیفکت `16153177930`، همراه با `SHA256SUMS.txt` و `pluginval-report.txt`).
- راهنمای نصب و استفاده ([USER-GUIDE.md](USER-GUIDE.md)) و اسکریپت‌های PowerShell.
- گزارش نهایی [docs/reports/phase-5.md](reports/phase-5.md) (`PASS`).

شرط پایان:
- [x] crash شناخته‌شده در سناریوهای اصلی وجود نداشته باشد.
- [x] build و install شخصی تکرارپذیر باشد.
- [x] کاربر بتواند بدون مراجعه به کد از پلاگین استفاده کند.

## قانون گزارش‌دهی
در پایان هر فاز:
- فایل گزارش در `docs/reports/phase-X.md` طبق [08-report-template.md](08-report-template.md) ساخته می‌شود.
- خلاصه گزارش در چت ارائه می‌شود.
- کارهای انجام‌شده، محیط تست، تست‌ها، اعداد، مشکلات، تصمیم‌ها و فاز بعدی ذکر می‌شود.
- اگر شرط پایان فاز پاس نشود، فاز بعدی شروع نمی‌شود مگر با تصمیم صریح کاربر.
