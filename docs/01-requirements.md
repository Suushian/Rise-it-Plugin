# 01 — Requirements

## نیازمندی‌های عملکردی

### ورودی
- **FR-01:** دریافت فایل صوتی از Windows Explorer با drag-and-drop.
- **FR-02:** دریافت فایل با دکمه Browse.
- **FR-03:** پشتیبانی حداقل از **WAV** و **AIFF** (شامل PCM 16/24-bit و `32-bit float` با حفظ headroom بالای `0 dBFS`)؛ **FLAC/MP3** در صورت پشتیبانی پایدار JUCE اضافه شوند.
- **FR-04:** نمایش waveform و انتخاب region با start/end marker.
- **FR-05:** تشخیص sample rate، تعداد کانال‌ها، طول، bit depth و peak ورودی.
- **FR-06:** محدودیت اولیه: طول منبع تا **60 ثانیه** و حجم فایل ورودی تا **50 MB**؛ مقادیر نهایی در فاز ۰ تأیید شوند.
- **FR-07:** اگر drag از Browser خود FL قابل اتکا نبود، مسیر Explorer + Browse مسیر رسمی باشد (`AD-04`).

### ساخت Riser و Preview
- **FR-10:** انتخاب طول بر حسب bar: `1, 2, 4, 8, 16`.
- **FR-11:** خواندن BPM از host (از طریق `AudioPlayHead` صرفاً در audio thread و انتقال امن به UI) با امکان override دستی؛ تغییر BPM پس از render باید وضعیت را `stale` کند.
- **FR-12:** دو حالت stretch/pitch: **Stretch** (موتور spectral/phase-vocoder مبتنی بر `Signalsmith Stretch`؛ نام پیش‌نویس قبلی: `Granular`) و **Tape** (سرعت و pitch به هم coupled) (`AD-06`).
- **FR-13:** کنترل Pitch تا `±24 semitone` با منحنی.
- **FR-14:** کنترل Stutter/retrigger همگام با grid (شتاب‌گیری پله‌ای روی grid برای اتمام دقیق آخرین slice روی bar line).
- **FR-15:** کنترل Filter: یک ماکروی `Filter` در سطح اول UI (تنظیم depth/amount حرکت منحنی preset) همراه با کنترل‌های دقیق **HP**، **LP** و **Resonance** در بخش `Advanced`.
- **FR-16:** کنترل Space شامل reverb/delay افزایشی.
- **FR-17:** کنترل Width از mono به wide با گزینه low-frequency mono safety (زیر ~120 Hz).
- **FR-18:** کنترل Level/fade و رفتار پایان: **Cut** یا **Ring** (با تفکیک صحیح نسبت به `Space` طبق [03-dsp-spec.md](03-dsp-spec.md)).
- **FR-19:** Noise layer اختیاری (white/pink فیلترشده).
- **FR-20:** کنترل Intensity که endpoint چند lane را هم‌زمان scale کند.
- **FR-21:** حداقل **۱۰ preset کاربردی** در نسخه اول.
- **FR-22:** **Batch variation (قطعی در v1 / فاز ۳ — رک. `AD-17`):** تولید **۳ یا ۵ واریاسیون** deterministic با `seed` مشخص و PRNG مستقل از پلتفرم (`AD-15`).
- **FR-23:** پخش Preview: شنیدن خروجی رندرشده در حالت `Ready` و امکان پیش‌شنیدن سریع region برش‌خورده منبع خام در حالت `Loaded` / `Stale`.

### خروجی و Drag
- **FR-30:** رندر آفلاین به **WAV 24-bit PCM**.
- **FR-31:** sample rate خروجی برابر project/host یا انتخاب دستی `44.1 / 48 kHz`.
- **FR-32:** نام فایل خوانا و یکتا، شامل bars/BPM/mode/نسخه/seed (مثلاً `RiseIt_4bar_128bpm_Stretch_v01_seed001.wav`). فایل‌های قبلی **هرگز overwrite نشوند** تا خطای file lock ویندوز یا خرابی clip در Playlist رخ ندهد.
- **FR-33:** ذخیره در پوشه پایدار کاربر (نوشتن atomic با فایل موقت و `rename`)، نه temp پاک‌شونده.
- **FR-34:** Drag-out فایل WAV به بیرون پلاگین با JUCE external file drag، **فقط** در وضعیت `Ready` (در وضعیت `Stale` غیرفعال باشد؛ `AD-12`).
- **FR-35:** اگر drag در نسخه‌ای از FL شکست خورد (یا کاربر ترجیح داد)، fallback واضح: `Export` / `Reveal in Explorer` و نمایش مسیر فایل.
- **FR-36:** **Batch drag (قطعی در v1 / `AD-17`):** درگ هم‌زمان تمام فایل‌های WAV یک batch (۳ یا ۵ فایل) در یک عملیات drag؛ در صورت عدم پذیرش multi-file drop توسط FL Studio 26 در spike فاز ۰، fallback رسمی: انتخاب/درگ تکی از لیست + `Reveal in Explorer`.

### State، Preset و تنظیمات
- **FR-40:** ذخیره تنظیمات کامل پلاگین در state پروژه (از جمله mode، BPM override، end behavior، tail، noise، seed، region و پارامترهای advanced).
- **FR-41:** embed کردن سمپل ورودی در state به‌صورت **فشرده و باینری** (FLAC بدون سربار Base64) همراه با متادیتای `gainScale` برای حفظ headroom فایل‌های `32-bit float` بالای `0 dBFS`، تا پروژه وابسته به مسیر فایل اصلی نماند (`AD-05`).
- **FR-42:** versioned state schema و migration ساده.
- **FR-43:** ذخیره/بارگذاری presetهای کاربر.
- **FR-44:** cache رندر نباید بخش اجباری state پروژه باشد.
- **FR-45:** تنظیمات سراسری کاربر (مثل مسیر پیش‌فرض پوشه Export) در فایل تنظیمات محلی سیستم ذخیره شوند، نه صرفاً داخل state هر پروژه.

## نیازمندی‌های غیرعملکردی
- **NFR-01:** پلاگین VST3 (فرض اولیه: Effect با audio pass-through روی Mixer؛ `AD-14`) در **FL Studio 26** بدون crash شناسایی و load شود.
- **NFR-02:** رندر یک riser چهار bar در 128 BPM روی سیستم هدف معمولاً **کمتر از ۵ ثانیه** طول بکشد؛ عدد نهایی بعد از benchmark فاز ۱ ثبت شود.
- **NFR-03:** UI هنگام رندر freeze نشود؛ worker thread، نمایش progress و امکان cancel داشته باشد.
- **NFR-04:** audio thread در preview و pass-through نباید allocation سنگین، file I/O یا lock طولانی داشته باشد.
- **NFR-05:** خروجی نهایی بدون clipping باشد؛ ceiling **صرفاً کاهنده/محدودکننده** با هدف `sample-peak ≤ -1.0 dBFS` و **`true-peak ≤ -1.0 dBTP`** (بررسی با oversampling 4×) بدون upward normalization مخرب روی سکوت یا tail.
- **NFR-06:** شروع/پایان فایل و مرزهای loop/stutter فاقد click ناخواسته باشند؛ micro-fade/crossfadeهای کوتاه ایمنی اعمال شوند.
- **NFR-07:** مصرف حافظه برای منبع 60 ثانیه‌ای stereo 48 kHz کنترل‌شده باشد؛ هدف اولیه **زیر 300 MB** برای کل پلاگین در سناریوی معمول.
- **NFR-08:** UI در scaleهای `100%`، `125%`، `150%` و `200%` خوانا بماند.
- **NFR-09:** متن‌ها و کنترل‌های اصلی کنتراست کافی (WCAG AA) داشته باشند و تمام متن‌های داخل UI پلاگین **انگلیسی یکدست** باشند (`AD-11` — مستندات پروژه فارسی می‌ماند).
- **NFR-10:** هیچ telemetry، network call یا وابستگی ابری در محصول وجود نداشته باشد.
- **NFR-11:** build تکرارپذیر با CMake، dependencyهای pinned و CI خودکار ویندوز (`windows-latest` + MSVC) باشد (`AD-13`).
- **NFR-12:** **مسیر لایسنس Private / شخصی (`AD-09`):** طبق تصمیم کاربر، پروژه **Private و صرفاً برای استفاده شخصی بدون انتشار عمومی/تجاری** است (بدون `LICENSE` عمومی open-source / کل حقوق محفوظ). پیش از افزودن کد وابسته به JUCE، ریپوی `Suushian/Rise-it-Plugin` باید در GitHub به **`Private`** تغییر داده شود تا توزیع سورس رخ ندهد. در صورت تصمیم آینده برای انتشار عمومی یا تجاری، شرایط AGPLv3 یا لایسنس تجاری JUCE باید جداگانه بررسی شود.

## معیارهای پذیرش نسخه شخصی v1
1. سناریوی end-to-end در **FL Studio 26**: load sample ← انتخاب bars ← render (تکی و Batch 3/5) ← drag WAV به Playlist ← پخش دقیق روی grid.
2. save/load پروژه FL (حتی پس از حذف/جابه‌جایی فایل اصلی و شامل ورودی `32-bit float`): سمپل و تنظیمات حفظ شوند.
3. حداقل **۲۷ از ۳۰** سناریوی ماتریس تست، طبق rubric تست شنیداری ([06-test-plan.md](06-test-plan.md)) پاس شوند.
4. drag-out تکی و batch روی **FL Studio 26** تأیید شود یا fallback رسمی (`Export` / `Reveal in Explorer` / drag تکی از batch) مستند و قابل استفاده باشد.
5. گزارش فازها (`docs/reports/phase-X.md`) و known limitations در ریپو موجود باشد.
