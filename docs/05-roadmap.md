# 05 — Roadmap / Phase Plan

> **وضعیت فعلی:** **فاز ۰ و فاز ۱ با وضعیت `PASS` بسته شدند**؛ **فاز ۲** (اتصال VST3، state باینری FLAC، `SettingsManager`، UI انگلیسی و Preview) **پیاده‌سازی و روی CI ویندوز + `pluginval` سطح ۵ پاس شد** (`PARTIAL` — در انتظار تست دستی FL Studio 26؛ رک. [reports/phase-2.md](reports/phase-2.md)). پایان هر فاز گزارش جداگانه دارد.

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

## فاز ۲ — اتصال VST3 و workflow حداقلی قابل استفاده *(کد و CI تکمیل — منتظر تست دستی FL Studio 26: `PARTIAL`)*
**هدف:** اولین نسخه واقعاً قابل استفاده در FL Studio.

کارها:
- [x] `PluginProcessor`: audio pass-through، خواندن `AudioPlayHead` با `std::atomic`، و **state باینری versioned** (`RSIT` v1 با FLAC 24-bit بدون Base64 + `gainScale` برای `32-bit float`؛ `AD-05`).
- [x] `SettingsManager` برای ذخیره سراسری مسیر پوشه Export (`%APPDATA%/RiseIt/settings.json`) با تشخیص مسیر OneDrive.
- [x] UI حداقلی (متن‌های انگلیسی یکدست و pure ASCII؛ `AD-11`): drop/browse، waveform، region markers قابل درگ، `Bars`/`BPM`/`Sync`/`Mode`/`End`/`Batch`، ماکروهای اصلی (`Intensity`, `Pitch`, `Filter`, `Resonance`, `Level`) و کشوی `Advanced`.
- [x] پخش **Preview** lock-free برای هر دو حالت منبع خام (`Loaded`/`Stale`) و خروجی رندرشده (`Ready`) + سوییچ سریع `Src`.
- [x] جریان `Render → Export (atomic, vNN) → Drag WAV` (تکی و Batch `3x/5x`) + `Reveal in Explorer`.
- [x] مدیریت دقیق وضعیت `Stale` (غیرفعال شدن Drag پس از تغییر پارامتر/BPM؛ `AD-12`).
- [ ] تست دستی save/load پروژه `.flp` روی FL Studio 26 کاربر (شامل حذف فایل اصلی و تست عدم overwrite فایل قفل‌شده).

خروجی:
- build `.vst3` قابل استفاده شخصی (CI Run `#47816093615`، Artifact ID `16058740597`، `pluginval v1.0.4` سطح ۵ `SUCCESS`).
- گزارش [reports/phase-2.md](reports/phase-2.md) همراه با چک‌لیست تست دستی FL Studio 26.

شرط پایان:
- [ ] سناریوی end-to-end در FL Studio 26 پاس شود.
- [ ] پروژه `.flp` save/load شود و سمپل (از جمله `32-bit float`) سالم بماند.
- [ ] drag-out (یا fallback تأییدشده) کار کند.

## فاز ۳ — کاربردی‌سازی موزیکال و presetها
**هدف:** رسیدن به معیار پوشش ۹۰٪ سناریوهای نماینده.

کارها:
- `Stutter` (شتاب‌گیری پله‌ای روی grid + سقف crossfade ایمن در نرخ‌های سریع مثل `1/64` در `174 BPM`).
- `Space` (reverb/delay)، `Width` (M/S + **Side HPF زیر 120 Hz**)، `Noise` (فیلتر اختصاصی)، و تفکیک کامل `Cut` / `Ring` نسبت به `Space` (`AD-10`).
- `Intensity`، نگاشت ماکروی `Filter` به HP/LP/Resonance، و curveهای پیشرفته.
- حداقل **۱۰ preset**: `Vocal Lift`, `Lead Rise`, `Drum Roll`, `Tape Up`, `Air Wash`, `Dark Tension`, `Wide Bloom`, `Snare Build`, `Noise Climb`, `Subtle Transition`.
- **Batch variation (`1 / 3 / 5` واریاسیون deterministic) + Batch drag** (قطعی در v1؛ `AD-17`).
- اجرای تست ماتریس ۳۰ سناریو (تست عددی خودکار + تست شنیداری کاربر).
- اصلاح presetها بر اساس نتیجه تست.

خروجی:
- preset library.
- گزارش `docs/reports/phase-3.md` با جدول پاس/رد ۳۰ سناریو.
- known limitations.

شرط پایان:
- حداقل **۲۷ از ۳۰** سناریو پاس شوند.
- خروجی‌ها از نظر level (`≤ -1.0 dBTP`)، timing، mono compatibility و tail قابل استفاده باشند.
- artifactهای شدید مستند یا اصلاح شوند.

## فاز ۴ — صیقل UI/UX مینیمال و حرفه‌ای
**هدف:** محصول از نظر ظاهر و تجربه استفاده به استاندارد شخصی کاربر برسد.

کارها:
- بازطراحی/صیقل layout طبق [04-ux-spec.md](04-ux-spec.md).
- typography، spacing، رنگ‌بندی، waveform، و drag affordance.
- keyboard navigation، tooltipهای انگلیسی، double-click reset و context menu.
- تست DPI scale (`100% / 125% / 150% / 200%`) روی ویندوز کاربر.
- بازبینی همه ۷ state (`Empty`, `Loaded`, `Rendering`, `Ready`, `Stale`, `Error`, `Dragging`).
- تأیید خلوت بودن سطح اول (۷ ماکروی صدا + ۴ سوئیچ compact).
- تست usability کوتاه با چند سمپل واقعی (معیار زیر ۳۰ ثانیه برای اولین خروجی).

خروجی:
- UI نهایی نسخه شخصی.
- گزارش `docs/reports/phase-4.md` با اسکرین‌شات/چک‌لیست.

شرط پایان:
- workflow اصلی بدون راهنما قابل انجام باشد.
- هیچ کنترل شکسته یا متن ناخوانا در scaleهای هدف نباشد.
- ظاهر با اصول مینیمال تعیین‌شده سازگار باشد.

## فاز ۵ — پایداری، بسته‌بندی شخصی و تحویل نهایی
**هدف:** نسخه قابل اتکا برای استفاده روزمره.

کارها:
- تست `pluginval` (اجرای خودکار روی CI ویندوز در صورت امکان + بررسی نتیجه).
- تست stress: فایل‌های بزرگ (تا 60s / 50 MB)، تغییر سریع parameter، cancel/render مکرر.
- تست save/load چندباره در FL Studio.
- بررسی نهایی مصرف حافظه (`< 300 MB`) و زمان رندر (`< 5 s` برای 4 bar @ 128 BPM).
- ساخت اسکریپت build/install شخصی برای ویندوز.
- نسخه‌گذاری، changelog و راهنمای کوتاه استفاده.
- گزارش نهایی و known limitations.

خروجی:
- VST3 build شخصی پایدار.
- راهنمای نصب و استفاده.
- گزارش نهایی `docs/reports/phase-5.md`.

شرط پایان:
- crash شناخته‌شده در سناریوهای اصلی وجود نداشته باشد.
- build و install شخصی تکرارپذیر باشد.
- کاربر بتواند بدون مراجعه به کد از پلاگین استفاده کند.

## قانون گزارش‌دهی
در پایان هر فاز:
- فایل گزارش در `docs/reports/phase-X.md` طبق [08-report-template.md](08-report-template.md) ساخته می‌شود.
- خلاصه گزارش در چت ارائه می‌شود.
- کارهای انجام‌شده، محیط تست، تست‌ها، اعداد، مشکلات، تصمیم‌ها و فاز بعدی ذکر می‌شود.
- اگر شرط پایان فاز پاس نشود، فاز بعدی شروع نمی‌شود مگر با تصمیم صریح کاربر.
