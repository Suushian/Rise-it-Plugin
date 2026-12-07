# 05 — Roadmap / Phase Plan

> **وضعیت فعلی:** ریپوی `Suushian/Rise-it-Plugin` متصل و مستندات بازبینی/ثبت شده‌اند. تصمیم‌های کلیدی نهایی شده: نام **`RiseIt`**، میزبان **FL Studio 26**، حضور **Batch Variation** در v1، و مسیر **Private / استفاده شخصی**. پیش از commit کد JUCE، تغییر وضعیت ریپو در GitHub از `Public` به `Private` الزامی است. پایان هر فاز گزارش جداگانه دارد.

## فاز ۰ — bootstrap، Private کردن ریپو، CI و spike حیاتی
**هدف:** Private کردن ریپو برای استفاده شخصی JUCE، راه‌اندازی build خودکار ویندوز، و اثبات اینکه مسیر A (به‌ویژه drag-out تکی و batch) روی **FL Studio 26** واقعی کاربر جواب می‌دهد.

کارها:
- [x] بررسی ریپو و ثبت/بازبینی مستندات پایه در `README.md` و `docs/`.
- [x] ثبت تصمیم‌های کلیدی کاربر: نام `RiseIt`، لایسنس/استفاده `Private`، میزبان `FL Studio 26`، و حضور `Batch Variation` در v1.
- [ ] **تغییر وضعیت ریپو در GitHub از `Public` به `Private`** پیش از commit کد وابسته به JUCE (`AD-09`).
- [ ] نهایی کردن نوع پلاگین در FL Studio 26 (`Effect` با pass-through یا `Instrument`؛ `AD-14`).
- [ ] انتخاب و pin کردن نسخه JUCE، `Signalsmith Stretch` و فریم‌ورک تست (`Catch2` یا `doctest`).
- [ ] ساخت اسکلت حداقلی CMake + JUCE VST3 (با audio pass-through و نام محصول `RiseIt`).
- [ ] راه‌اندازی **GitHub Actions workflow (`windows-latest` + MSVC)** با trigger هدفمند/دستی (برای مدیریت سهمیه دقیقه‌های ریپوی Private) جهت تولید artifact `.vst3` ویندوز (`AD-13`).
- [ ] spike **drag-out** روی سیستم ویندوز و **FL Studio 26** کاربر: درگ **یک WAV ثابت** و **درگ هم‌زمان چند WAV (batch drag)** به Playlist (`AD-17`).
- [ ] spike **drag-in** از Windows Explorer.
- [ ] ثبت نتیجه spike و تصمیم fallback (`Reveal in Explorer` و drag تکی از batch) در صورت نیاز.

خروجی:
- ریپوی `Private` با docs، اسکلت CMake/VST3 و workflow ساخت ویندوز.
- گزارش `docs/reports/phase-0.md`.
- تصمیم قطعی درباره drag-out تکی و batch روی FL Studio 26.

شرط پایان:
- ریپو در وضعیت `Private` قرار گرفته و تصمیم استفاده شخصی JUCE ثبت شده باشد.
- `.vst3` در CI ویندوز build و در **FL Studio 26** کاربر load شود.
- drag-out (تکی و batch) تأیید شود یا fallback رسمی مستند شود.
- build دستورالعمل تکرارپذیر داشته باشد.

## فاز ۱ — موتور آفلاین و خروجی WAV
**هدف:** ساخت هسته DSP مستقل از UI و قابل تست خودکار روی Linux و Windows.

کارها:
- `SourceManager` برای decode (شامل `32-bit float` با `gainScale`)، trim و waveform data.
- `RenderEngine` با worker thread، snapshot immutable، progress و cancel.
- پیاده‌سازی اولیه `Stretch` (Signalsmith با **جبران latency/pre-roll**)، `Tape` (با **انتگرال عددی منحنی سرعت** و loop crossfade)، `Filter`، `Amp` و `Safety` (DC remove، micro-fades، ceiling کاهنده `-1.0 dBTP` با oversampling 4×، TPDF dither با silence auto-mute).
- PRNG مستقل از پلتفرم (`AD-15`).
- `ExportManager`: نوشتن atomic WAV 24-bit با نسخه‌گذاری افزایشی `vNN` (بدون overwrite).
- تست‌های واحد برای طول، grid، latency compensation، انتگرال Tape در `+24 st`، true-peak، silence، click و determinism.
- benchmark اولیه روی منبع ۶۰ ثانیه‌ای.

خروجی:
- کتابخانه/ماژول render قابل تست (پاس‌شده روی Linux و Windows MSVC CI).
- چند fixture صوتی ساختگی/آزاد.
- گزارش `docs/reports/phase-1.md` با benchmark و known artifacts.

شرط پایان:
- یک سمپل ورودی به riser چهار bar دقیق روی bar line تبدیل و WAV معتبر تولید شود.
- تست‌های واحد پایه پاس شوند.
- UI هنوز الزاماً کامل نیست.

## فاز ۲ — اتصال VST3 و workflow حداقلی قابل استفاده
**هدف:** اولین نسخه واقعاً قابل استفاده در FL Studio.

کارها:
- `PluginProcessor`: audio pass-through، خواندن `AudioPlayHead` با `std::atomic`، و **state باینری versioned** (FLAC بدون Base64 + `gainScale` برای `32-bit float`؛ `AD-05`).
- `SettingsManager` برای ذخیره سراسری مسیر پوشه Export (`%APPDATA%/RiseIt/settings.json`).
- UI حداقلی (متن‌های انگلیسی یکدست؛ `AD-11`): drop/browse، waveform، region markers، bars، BPM، ماکروهای اصلی.
- پخش **Preview** برای هر دو حالت منبع خام (`Loaded`/`Stale`) و خروجی رندرشده (`Ready`).
- جریان `Render → Export (atomic, vNN) → Drag WAV` (+ `Reveal in Explorer`).
- مدیریت دقیق وضعیت `Stale` (غیرفعال شدن Drag پس از تغییر پارامتر/BPM؛ `AD-12`).
- تست دستی save/load پروژه `.flp` روی FL Studio کاربر (شامل حذف فایل اصلی و تست عدم overwrite فایل قفل‌شده).

خروجی:
- build `.vst3` قابل استفاده شخصی (از CI ویندوز).
- گزارش `docs/reports/phase-2.md` همراه با چک‌لیست تست دستی FL.

شرط پایان:
- سناریوی end-to-end در FL پاس شود.
- پروژه save/load شود و سمپل (از جمله `32-bit float`) سالم بماند.
- drag-out یا fallback تأییدشده کار کند.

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
