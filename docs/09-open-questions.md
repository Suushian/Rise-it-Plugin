# 09 — Open Questions / Temporary Assumptions

## موارد مشخص‌شده (پاسخ‌های کاربر)
- **نام نهایی محصول:** **`RiseIt`** (`AD-16`) — کانتینر باینری `RSIT`، پوشه Export پیش‌فرض `Documents/RiseIt/Exports`.
- **آدرس ریپو:** `https://github.com/Suushian/Rise-it-Plugin`
- **مسیر لایسنس / انتشار:** **Private / استفاده شخصی بدون انتشار عمومی** (`AD-09`). *(اقدام باقی‌مانده: ریپو فعلاً روی GitHub در حالت `Public` است و پیش از commit کد JUCE باید به `Private` تغییر داده شود.)*
- **سیستم‌عامل تأییدشده (از لاگ فاز ۰):** **Windows 11 x64** *(پوشه `Documents` پیش‌فرض روی OneDrive است؛ retry کوتاه برای atomic `rename` + امکان تغییر مسیر Export محلی در فاز ۱/۲ اعمال می‌شود)*.
- **نسخه میزبان هدف:** **FL Studio 26** (تست لود، drag-in و drag-out تکی/batch در فاز ۰ تأیید شد).
- **Batch Variation و Batch Drag (`FR-22/36`):** **قطعی در نسخه اول (v1 / فاز ۳)** (`AD-17`).
- **نقش پلاگین در FL Studio 26:** **VST3 Effect با audio pass-through** روی Mixer (تأییدشده در تست فاز ۰؛ `AD-14`).
- **شاخه پیش‌فرض:** `main` | **شاخه فعال نشست:** `arena/3608123c-rise-it-plugin`.

## سؤال‌های باز باقی‌مانده (غیرمسدودکننده برای فاز ۱)
1. **sample rate غالب پروژه‌ها:** `44.1 kHz` یا `48 kHz`؟ *(هر دو پشتیبانی می‌شوند؛ فرض مرجع: `48 kHz`.)*
2. **زبان متن‌های داخل UI پلاگین:** انگلیسی یکدست (`AD-11` — در فاز ۰ تأیید شد).
3. **مسیر نصب VST3 شخصی و پوشه Export دلخواه:** استاندارد (`C:\Program Files\Common Files\VST3`) و مسیر محلی خارج از OneDrive در صورت تمایل.
4. **محدودیت حجم state پروژه (`.flp`):** آیا حساسیت خاصی وجود دارد؟
5. **تست شنیداری ۳۰ سناریو در فاز ۳:** اجرا توسط کاربر روی FL Studio 26.

## فرض‌های موقت تا زمان پاسخ
- پلتفرم هدف: **Windows x64** (`Windows 10/11`) — sample rate مرجع: `48 kHz` (با پشتیبانی کامل از `44.1 kHz`).
- میزبان: **FL Studio 26** *(قطعی)*.
- فرمت و نقش: **VST3 Effect با audio pass-through**.
- زبان سورس: **C++20** (fallback به `C++17`).
- Build رسمی: **CMake + MSVC** (خودکار روی GitHub Actions `windows-latest` با trigger هدفمند).
- استفاده و لایسنس: **Private / شخصی غیرمنتشر** *(قطعی — مشروط به تبدیل ریپو به `Private` پیش از کد JUCE)*.
- حالت‌های Stretch/Pitch: **`Stretch` (Signalsmith spectral)** و **`Tape`**.
- Batch Variation: **`1 / 3 / 5` واریاسیون deterministic + Batch drag** *(قطعی در v1)*.
- فرمت State: **کانتینر باینری `RSIT` v1** (JSON metadata + FLAC خام + `gainScale`).
- خروجی: **WAV 24-bit PCM**، ceiling کاهنده `≤ -1.0 dBTP`، بدون overwrite (`vNN`).
- طول منبع اولیه: حداکثر **60 ثانیه** و **50 MB**.
- رابط کاربری: تک‌صفحه‌ای، تیره، مینیمال، **متن انگلیسی یکدست**، با Drag غیرفعال در حالت `Stale`.
