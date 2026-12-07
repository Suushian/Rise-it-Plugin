# 09 — Open Questions / Temporary Assumptions

## موارد مشخص‌شده (پاسخ‌های کاربر)
- **نام نهایی محصول:** **`RiseIt`** (`AD-16`) — کانتینر باینری `RSIT`، پوشه Export پیش‌فرض `Documents/RiseIt/Exports`.
- **آدرس ریپو:** `https://github.com/Suushian/Rise-it-Plugin`
- **مسیر لایسنس / انتشار:** **Private / استفاده شخصی بدون انتشار عمومی** (`AD-09`). *(اقدام باقی‌مانده: ریپو فعلاً روی GitHub در حالت `Public` است و پیش از commit کد JUCE باید به `Private` تغییر داده شود.)*
- **نسخه میزبان هدف:** **FL Studio 26** (Windows x64).
- **Batch Variation و Batch Drag (`FR-22/36`):** **قطعی در نسخه اول (v1 / فاز ۳)** + تست spike درگ هم‌زمان چند WAV در فاز ۰ (`AD-17`).
- **شاخه پیش‌فرض:** `main` | **شاخه فعال نشست:** `arena/3608123c-rise-it-plugin`.

## سؤال‌های باز باقی‌مانده (غیرمسدودکننده برای مستندات)
1. **تغییر وضعیت ریپو به `Private` *(فوری پیش از کدنویسی JUCE)*:** آیا خودتان از `Settings → Danger Zone` در GitHub ریپو را `Private` می‌کنید یا مایلید پس از تأیید شما انجام شود؟
2. **نسخه ویندوز و sample rate غالب پروژه‌ها:** Windows 10 یا 11 x64؟ و `44.1 kHz` یا `48 kHz`؟
3. **نوع پلاگین در FL Studio 26:** به‌عنوان **Effect** روی Mixer (با audio pass-through) باشد یا **Instrument** در Channel Rack؟
4. **زبان متن‌های داخل UI پلاگین:** تأیید استفاده از **انگلیسی یکدست** (توصیه‌شده به دلیل محدودیت RTL/فارسی در JUCE؛ `AD-11`).
5. **مسیر نصب VST3 شخصی کاربر:** استاندارد (`C:\Program Files\Common Files\VST3`) است یا مسیر سفارشی؟
6. **محدودیت حجم state پروژه (`.flp`):** آیا محدودیت یا حساسیت خاصی وجود دارد؟
7. **تست دستی و شنیداری:** آیا تست‌های دستی FL Studio 26 (spike درگ‌اوت فاز ۰ و ماتریس شنیداری ۳۰ سناریو در فاز ۳) را خود کاربر روی سیستم ویندوز انجام می‌دهد؟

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
