# 03 — DSP Specification

> **فرمت پردازش داخلی:** تمام مراحل زنجیره به‌صورت `32-bit float` (با محاسبات `double` برای فیلترها، زمان‌بندی و انتگرال سرعت) پردازش می‌شوند و فقط در مرحله نهایی به `24-bit PCM` تبدیل می‌شوند.

## زنجیره پردازش (Signal Chain)
```text
Source region (trim)
→ DC removal / input trim
→ Loop / extend با crossfade کوتاه (2–10 ms)
   [در حالت Tape: طول پیش‌بافر بر اساس انتگرال منحنی سرعت محاسبه می‌شود]
→ Stretch (Spectral) / Tape pitch automation (با جبران latency / pre-roll)
→ Stutter / retrigger (quantized grid-locked, crossfade ایمن)
→ Filter automation (HP / LP / resonance)
→ Noise layer injection (پیش‌فرض: فیلتر اختصاصی همگام با منحنی build)
→ Dry Amp / fade-in
→ Dry Gate روی bar line (تفکیک Cut و Ring):
   ├─ اگر Ring: قطع سیگنال خشک روی bar line با micro-fade + افزودن tailSec سکوت
   └─ اگر Cut : ادامه بدون padding
→ Space: reverb / delay (wet افزایشی)
→ Width: M/S + low-frequency mono safety (HPF ~120 Hz روی کانال Side)
→ End behavior نهایی:
   ├─ اگر Cut : قطع کامل خروجی (شامل tail) دقیقاً روی bar line با micro-fade
   └─ اگر Ring: حفظ tail تا پایان tailSec با fade-out نرم انتهایی
→ Safety: DC removal، micro-fades (1–5 ms)، ceiling کاهنده (-1.0 dBTP)، TPDF dither
→ WAV export (24-bit PCM)
```

> **چرا `Dry Gate` قبل از `Space` است؟ (`AD-10`)**  
> در حالت **Ring** باید منبع خشک دقیقاً روی drop (bar line) تمام شود و reverb/delay به‌طور طبیعی در طول `tailSec` ادامه یابند. در حالت **Cut** برش نهایی *بعد از* `Space` انجام می‌شود تا حتی tail هم روی drop تمیز خفه شود.

## زمان و grid
- طول اصلی build: `durationSec = bars × beatsPerBar × 60.0 / BPM`.
- طول فایل نهایی:
  - حالت **Cut:** دقیقاً `round(durationSec × sampleRate)` نمونه.
  - حالت **Ring:** `round((durationSec + tailSec) × sampleRate)` نمونه (نقطه drop همچنان دقیقاً روی `durationSec` قرار دارد).
- فرض اولیه: `4/4`. اگر host time signature متفاوت بود، در نسخه اول یا به `4/4` محدود می‌شود یا override دستی دارد.
- تمام stutter gridها بر اساس BPM فعال محاسبه می‌شوند.
- تغییر BPM بعد از render باید وضعیت خروجی را `stale` کند و دکمه Drag را قفل نماید (`AD-12`).

## منحنی‌ها
هر lane حداقل این کنترل‌ها را دارد:
- `startAmount`
- `endAmount`
- `curve`: `Linear`، `Exponential`، `S-Curve`
- `bend/shape` در `Advanced`

قانون: منحنی‌ها باید deterministic، پیوسته و بدون پرش ناگهانی باشند، مگر در نقاطی که کاربر `Stutter` یا `Cut` را فعال کرده است.

## Pitch / Stretch
- **بازه:** `-24` تا `+24 semitone`.
- **حالت `Stretch`** *(نام پیش‌نویس قبلی: `Granular` — رک. `AD-06`)*:
  - مبتنی بر `Signalsmith Stretch` (**spectral / phase-vocoder**، نه grain-cloud granular).
  - تغییر pitch مستقل از طول نهایی؛ مناسب buildهای طولانی و vocal/pad.
  - **جبران latency / pre-roll:** تأخیر داخلی موتور باید با تغذیه pre-roll و discard دقیق نمونه‌های latency در رندر آفلاین جبران شود تا timing و endpoint دقیقاً روی bar line بیفتند.
  - *(یادداشت آینده: در صورت نیاز به بافت grain-cloud واقعی، به‌عنوان حالت سوم در نسخه‌های بعد اضافه می‌شود.)*
- **حالت `Tape`**:
  - سرعت و pitch به هم coupled هستند: `speed(t) = 2^(semitones(t) / 12)`.
  - در `+24 semitone` سرعت پخش **۴ برابر** می‌شود؛ بنابراین طول منبع loopشده پیش از resampling باید از **انتگرال عددی `∫ speed(t) dt`** روی بازه `[0, durationSec]` به اضافه حاشیه interpolation محاسبه شود تا سمپل وسط build تمام نشود.
  - مرزهای loop با crossfade کوتاه (`2–10 ms`، equal-power یا linear) نرم شوند تا click ایجاد نشود.
- در stretchهای شدید، artifactها باید در تست شنیداری ثبت شوند.
- Pitch endpointهای موزون رایج در presetها: `+7`، `+12`، `+19`، `+24`.

## Stutter
- نرخ‌ها: `Off`, `1/4`, `1/8`, `1/16`, `1/32`, `1/64`.
- **مدل شتاب‌گیری (Acceleration):** **پله‌ای روی grid (quantized stepped divisions)** (مثلاً تقسیم متوالی build به بخش‌های `1/4 → 1/8 → 1/16 → 1/32 → 1/64`) تا آخرین slice همیشه دقیقاً روی bar line پایان یابد.
- **منبع slice:**
  - پیش‌فرض: **moving playhead** (برداشت slice از ابتدای هر پله/نقطه فعلی grid).
  - گزینه `Advanced`/preset: **frozen slice** (تکرار یک برش ثابت انتخابی).
- **Crossfade ایمن:** هدف `2–5 ms`، اما با سقف **`min(targetMs, sliceLengthMs × 0.25)`** تا در نرخ‌های بسیار سریع (مثلاً `1/64` در `174 BPM` که کل slice حدود `21.5 ms` است) هم‌پوشانی یا افت انرژی غیرعادی رخ ندهد.

## Filter
- **سطح اول UI:** یک ماکروی `Filter` (`0.0` تا `1.0`) که دامنه حرکت (depth/sweep amount) منحنی HP/LP تعریف‌شده در preset را scale می‌کند.
- **بخش `Advanced`:**
  - High-pass: حدود `20 Hz` تا `2 kHz`.
  - Low-pass: حدود `200 Hz` تا `20 kHz`.
  - Resonance: `0.0` تا مقدار ایمن (مثلاً `0.85`–`0.9` نرمالایزشده، بدون self-oscillation) همراه با جبران gain.
- هدف: باز شدن تدریجی فرکانس‌ها بدون سوت کشیدن یا spike ناگهانی سطح صدا.

## Noise layer
- نویز **white** یا **pink** deterministic (تولیدشده با PRNG ثابت مبتنی بر `seed`).
- مقدار (`noiseAmount`) مستقل در `Advanced`، سوییچ `Off/On` در سطح اول، و تحت تأثیر `Intensity`.
- **مسیریابی فیلتر:** به‌صورت پیش‌فرض پس از فیلتر منبع و با **فیلتر اختصاصی خود** (HP/BP همگام با منحنی build) تزریق می‌شود تا منبع اصلی را mask نکند؛ default پایین.

## Space
- **Reverb:** wet افزایشی، decay متوسط تا بلند.
- **Delay:** همگام با تمپو (`1/8 dotted` یا `1/4`)، feedback کنترل‌شده.
- در حالت `Ring`، بافر پس از bar line به اندازه `tailSec` (`0.5` تا `4.0` ثانیه) با ورودی خشک صفر ادامه می‌یابد تا tail طبیعی ثبت شود.
- در حالت `Cut`، کل خروجی (شامل tail) دقیقاً روی drop قطع می‌شود.

## Width
- پردازش **Mid/Side (M/S)** با منحنی از mono/near-mono به wide.
- **Low-frequency mono safety:** اعمال یک **HPF روی کانال Side** (فرکانس پیش‌فرض `120 Hz`، شیب `12` یا `24 dB/oct`) در صورت فعال بودن گزینه — ساده‌تر و از نظر فازی ایمن‌تر از crossover کامل.
- بررسی **phase correlation** در تست‌ها تا هنگام پخش mono، phase cancellation شدید رخ ندهد.

## Safety
- DC removal در ابتدا و انتهای زنجیره.
- micro-fade در لبه‌های فایل (`1–5 ms`).
- **Ceiling صرفاً کاهنده (downward-only):** محدودکننده/ceiling ایمن با هدف `sample-peak ≤ -1.0 dBFS` و **`true-peak ≤ -1.0 dBTP`** (ارزیابی با oversampling 4×).
- **بدون upward normalization خودکار:** تا ورودی سکوت (silence) باعث تقسیم بر صفر یا بالا آمدن noise floor نشود و داینامیک/tail حفظ گردد.
- **Dither:** TPDF dither در تبدیل `float32 → 24-bit PCM`؛ روی فریم‌های سکوت مطلق اعمال نشود (auto-mute) تا تست silence خروجی صفر تمیز بدهد.

## Batch variation و Determinism (`AD-15`, `AD-17`)
- **قطعی در نسخه اول (v1 / فاز ۳):** تولید `1` (تکی)، `3` یا `5` واریاسیون محدود و کنترل‌شده پیرامون preset انتخابی (در `curve`، چگالی `stutter`، `space`، `width` یا `noise`).
- **تولید عدد تصادفی مستقل از پلتفرم:** استفاده از الگوریتم ثابت مثل `splitmix64` / `xoshiro256**` با تبدیل دستی `uint64_t → double` (عدم اتکا به `std::uniform_real_distribution` به دلیل تفاوت پیاده‌سازی بین MSVC و libstdc++).
- خروجی‌ها با `seed` یکسان باید bit-consistent (یا در محدوده tolerance floating-point مستند در تست) و از نظر نام و محتوا قابل تشخیص باشند.
