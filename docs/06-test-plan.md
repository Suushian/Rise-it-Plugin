# 06 — Test Plan

## لایه‌های تست و مسئولیت اجرا
| لایه | شرح | محیط اجرا |
|---|---|---|
| **1. Unit tests** | محاسبه طول، grid، انتگرال سرعت Tape، جبران latency، منحنی‌ها، PRNG مستقل از پلتفرم، نام‌گذاری `vNN`، state migration، safety | خودکار (Sandbox Linux + CI Windows MSVC) |
| **2. Golden audio tests** | خروجی render برای fixtureهای مشخص با tolerance عددی | خودکار (CI) |
| **3. Integration tests** | load / render / atomic export / cancel / binary state save-load | خودکار (CI) |
| **4. Plugin compatibility** | اجرای `pluginval` روی `.vst3` در فاز ۵ | خودکار (CI Windows) / دستی |
| **5. FL manual tests** | scan، load، audio pass-through، preview، drag، DPI scale، save/load `.flp` | دستی روی ویندوز کاربر |
| **6. Listening tests** | کیفیت موزیکال، artifact و امتیازدهی ماتریس ۳۰ سناریو | دستی روی ویندوز کاربر |
| **7. Stress tests** | فایل بزرگ (60s/50MB)، تغییر سریع parameter، render/cancel مکرر | ترکیبی (CI + دستی) |

## ماتریس پوشش ۹۰٪
**۶ سبک × ۵ نوع منبع = ۳۰ سناریو.**

سبک‌ها:
- House / Tech House
- Melodic Techno / Progressive
- Trance
- Hip-hop / Trap
- Drum & Bass
- Dubstep / Bass Music

منابع:
- Vocal phrase
- Synth lead / stab
- Drum loop / percussion
- Noise / texture / field recording
- Short full-mix excerpt

## Rubric پاس شدن یک سناریو
یک سناریو پاس می‌شود اگر:
- طول و endpoint دقیقاً روی grid (bar line) درست باشد.
- خروجی clipping نداشته باشد (`sample-peak ≤ -1.0 dBFS` و **`true-peak ≤ -1.0 dBTP`** با oversampling 4×).
- click/pop ناخواسته در ابتدا، انتها، مرز loop و مرز stutter وجود نداشته باشد.
- با preset یا حداکثر ۳ تغییر کنترل قابل استفاده شود.
- امتیاز شنیداری کاربر/تستر حداقل **۴ از ۵** باشد.
- در پخش mono، phase cancellation شدید رخ ندهد (میانگین correlation غیرمنفی پایدار).

هدف: **حداقل ۲۷ از ۳۰**.

## تست‌های اختصاصی DSP
- **Tape integral:** در `+24 semitone` (سرعت ۴×) و طول ۱۶ bar، سمپل وسط build تمام نشود و مرز loop click نداشته باشد.
- **Stretch latency:** در حالت `Stretch` (Signalsmith)، latency و pre-roll دقیق جبران شوند و impulse/transient مرجع روی bar line هم‌تراز بماند.
- **Cut vs Ring:**
  - `Cut`: طول فایل دقیقاً برابر `durationSec` و پس از micro-fade نهایی هیچ tail اضافه‌ای نماند.
  - `Ring`: سیگنال خشک روی `durationSec` قطع شود و tail reverb/delay تا `durationSec + tailSec` به‌طور طبیعی محو شود.
- **Stutter fast grid:** در نرخ `1/64` و `174 BPM` (طول slice ~`21.5 ms`)، سقف crossfade (`≤ 25%` طول slice) درست عمل کند و آخرین slice روی grid پایان یابد.
- **Low-end mono safety:** با فعال بودن Side HPF زیر `120 Hz`، انرژی کانال Side در فرکانس‌های زیر `120 Hz` به‌وضوح تضعیف شود.
- **Cross-platform determinism:** با `seed` یکسان، خروجی PRNG روی GCC (Linux) و MSVC (Windows) یکسان باشد.

## تست Drag و فایل‌های خروجی
- drag یک WAV تکی به Playlist (Track label و فضای خالی).
- drag بعد از تغییر BPM و re-render.
- **قفل بودن Drag در حالت `Stale`:** پس از تغییر BPM یا پارامتر، دکمه Drag غیرفعال شود (`AD-12`).
- **عدم overwrite / فایل قفل‌شده در ویندوز:** رندر متوالی در حالی که فایل قبلی در FL Playlist باز است، فایل جدید `v02` بسازد و خطا ندهد.
- drag/export وقتی مسیر پوشه Export قابل نوشتن نیست (پیام خطای انگلیسی واضح، بدون crash).
- `Reveal in Explorer` fallback.
- **Batch drag (قطعی در v1؛ `AD-17`):** درگ هم‌زمان ۳ و ۵ فایل WAV به Playlist در **FL Studio 26** (و تست fallback درگ تکی از لیست واریاسیون‌ها).

## تست State (کانتینر باینری)
- save/load پروژه FL با سمپل embed شده (`RSIT` binary v1).
- حذف یا تغییر نام فایل صوتی اصلی بعد از save پروژه و بازگشایی مجدد.
- **ورودی `32-bit float` با peak بالای `0 dBFS`:** حفظ دقیق headroom پس از encode به FLAC + `gainScale` و decode مجدد (بدون clip).
- load/save preset کاربر.
- migration از schema version قدیمی به جدید و مدیریت امن state خراب/ناقص.
- بررسی حجم state (عدم وجود سربار Base64) و عدم تغییر آن توسط مسیر Export سراسری.

## تست UI و زبان
- خوانایی و عدم شکستن layout در scaleهای `100%`, `125%`, `150%`, `200%`.
- نبود متن فارسی/RTL شکسته در UI (انگلیسی یکدست؛ `AD-11`).
- رفتار `Preview` در حالت `Loaded` (منبع خام) و `Ready` (خروجی رندرشده).
- کنترل با کیبورد، double-click reset و tooltipها.

## تست Performance
- منبع `1 s`، `10 s`، `60 s`.
- خروجی `1`، `4`، `16 bar`.
- BPMهای `70`، `128`، `174`.
- sample rateهای `44.1` و `48 kHz`.
- ثبت زمان رندر (هدف `< 5 s` برای 4 bar @ 128 BPM)، peak memory (هدف `< 300 MB`) و artifactها.

## تست Safety
- ورودی **سکوت مطلق** (عدم تقسیم بر صفر، عدم بالا آوردن noise floor، و auto-mute شدن dither).
- ورودی خیلی بلند (شامل `float32` بالای `0 dBFS`).
- ورودی دارای DC offset.
- ورودی mono.
- ورودی stereo با phase مشکل‌دار (مثلاً out-of-phase کامل).
- فایل unsupported یا خراب/truncate شده.
- مسیر export نامعتبر یا read-only.

## Fixtureها
- fixtureهای صوتی داخل ریپو باید **ساختگی یا دارای مجوز آزاد** باشند (حتی پس از Private شدن ریپو برای جلوگیری از حجم اضافی و مسائل حقوقی).
- سمپل‌های واقعی/دارای کپی‌رایت کاربر فقط به‌صورت محلی و خارج از ریپو استفاده شوند.
- golden fileها باید کوچک و قابل بازتولید با اسکریپت باشند.
