# راهنمای کوتاه استفاده از RiseIt v1.0.0 (by SUSHIAN)

**RiseIt** یک پلاگین **VST3** ساخت **Riser / Downlifter** آفلاین (ویندوز `x64` — بهینه‌شده برای **FL Studio 26**) است که از هر سمپل یا لوپ صوتی، خروجی **WAV 24-bit** تمیز، هماهنگ با تمپو (`BPM`) و آماده درگ مستقیم به **Playlist** تولید می‌کند.

---

## ۱. نصب سریع در Windows 11 x64
> **نکته:** قبل از جایگزین کردن نسخه جدید، حتماً **FL Studio** را ببندید تا فایل `.vst3` قفل نباشد.

### روش الف — نصب خودکار با PowerShell (پیشنهادی)
فایل zip دانلودشده را extract کنید، داخل پوشه PowerShell باز کنید و یکی از دستورهای زیر را بزنید:

- **نصب سیستمی (نیازمند Run as Administrator):**
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1
  ```
  *(مسیر نصب: `C:\Program Files\Common Files\VST3\RiseIt.vst3`)*

- **نصب کاربری (بدون نیاز به دسترسی Administrator):**
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1 -UserLocal
  ```
  *(مسیر نصب: `%LOCALAPPDATA%\Programs\Common\VST3\RiseIt.vst3`)*

- **حذف پلاگین (Uninstall):**
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1 -Uninstall
  ```

### روش ب — نصب دستی
پوشه کامل **`RiseIt.vst3`** را در مسیر `C:\Program Files\Common Files\VST3\` کپی کنید.

### شناسایی در FL Studio 26
1. **Options → Manage plugins**
2. کلیک روی **Find installed plugins**
3. جستجوی **`RiseIt`** *(Vendor: **`SUSHIAN`**, Version: **`1.0.0`**)* و افزودن به Mixer Slot.

---

## ۲. ساخت اولین Riser در کمتر از ۳۰ ثانیه
1. **لود سمپل:** یک فایل صوتی (`WAV`, `FLAC`, `AIFF`, `MP3` — حداکثر **۶۰ ثانیه** و **۵۰ مگابایت**) را روی موج‌نگار بیندازید یا با **`Ctrl+O`** انتخاب کنید. *(در صورت نیاز می‌توانید با کشیدن لبه‌های موج‌نگار، بازه دلخواه از سمپل را انتخاب کنید.)*
2. **انتخاب پریست (اختیاری):** کلید **`P`** را بزنید تا مرورگر **۱۱۲ پریست کارخانه‌ای** در **۱۳ دسته‌بندی** باز شود *(از جمله `Vocal`, `Synth`, `Drums`, `Tape`, `Atmosphere`, `Tension`, `Bass`, `Stereo`, `Noise`, `Trap`, `Cinematic`, `Downlifter`, `Utility`)* یا با فلش‌های `<` و `>` بالای صفحه ورق بزنید.
3. **تنظیم سریع طول و حس:**
   - **طول (`BARS`):** `1`, `2`, `4`, `8` یا `16` میزان (میانبر کلیدهای **`1` تا `5`**).
   - **تمپو:** به‌صورت پیش‌فرض روی **`SYNC`** با FL Studio قفل است؛ برای BPM دستی، `SYNC` را خاموش کنید.
   - **گوی مرکزی `INTENSITY`:** شدت کلی صعود/افت تمام لاین‌ها را هم‌زمان کنترل می‌کند.
   - **۶ ناب پیرامونی:** `PITCH` (`-24..+24 ST`)، `STUTTER`، `FILTER`، `SPACE`، `WIDTH`، `LEVEL`.
   - **سوئیچ‌های سریع:** `Stretch | Tape` (کشش طیفی یا سرعت نوار)، `Cut | Ring` (قطع دقیق سر ضرب یا دم ریورب/دیلی `0.5..4.0 s`)، `Noise` (`Off / Wht / Pnk`).
4. **رندر:** دکمه **`Render Riser`** (یا **`Enter`**) را بزنید.
5. **شنود و مقایسه:** با **`Space`** خروجی را بشنوید؛ دکمه **`Src`** صدای خام ورودی را برای مقایسه A/B پخش می‌کند.
6. **درگ به Playlist:** دکمه سبز **`Drag WAV to Playlist →`** را مستقیم روی Playlist در FL Studio بکشید و رها کنید!

> **نکته قفل ایمنی:** اگر بعد از رندر هر نابی را تغییر دهید، وضعیت به **`STALE`** می‌رود و دکمه به **`Re-Render Riser`** (کهربایی) تبدیل می‌شود تا هیچ‌وقت فایل قدیمی را اشتباهی درگ نکنید.

---

## ۳. امکانات پیشرفته
- **کشوی `More ▾` (کلید `A`):**
  - شکل منحنی (`Linear`, `S-Curve`, `Exponential`) و خمیدگی **`Bend`** (`-1..+1`).
  - شروع گام **`Pitch Start`** (`-24..+24 ST`) برای ساخت Sweepهای دو‌اکتاوه یا Spin-Up.
  - فرکانس دقیق `HP/LP` و `Resonance`، نرخ و منبع `Stutter` (`Moving` / `Frozen` از `1/4` تا `1/64`)، تعادل `Reverb/Delay`، `Low-End Mono Safety` (`120 Hz` مونو برای بیس تمیز).
  - **`Batch 1x | 3x | 5x`:** تولید هم‌زمان ۳ یا ۵ واریاسیون متفاوت و تکرارپذیر بر اساس `Seed`! می‌توانید تک‌تک آنها را بشنوید و هرکدام (یا همه باهم) را به Playlist درگ کنید.
- **ذخیره و علاقه‌مندی پریست (`P`):** روی ستاره هر پریست کلیک کنید تا به Favorites اضافه شود، یا با **`Save`** تنظیمات خود را به‌صورت JSON ذخیره کنید.
- **راست‌کلیک و دبل‌کلیک روی ناب‌ها:**
  - **Double-click:** بازگشت به مقدار پیش‌فرض.
  - **Hold `Shift` + Drag:** تنظیم فوق‌دقیق (fine adjust).
  - **Right-click:** منوی `Reset to Default`، `Reset to Preset` و `Copy Value`.
- **تنظیمات (`Settings` — آیکون چرخ‌دنده):** تغییر پوشه خروجی WAV، انتخاب نرخ نمونه‌برداری (`Follow DAW | 44.1 kHz | 48 kHz`) و مقیاس نمایشگر (`100% / 125% / 150% / 200%`).

---

## ۴. میانبرهای صفحه‌کلید
| کلید | عملکرد |
|---|---|
| **`P`** | باز / بسته کردن مرورگر پریست (۱۱۲ پریست + جستجو + Favorites) |
| **`Space`** | پخش / توقف Preview |
| **`Enter`** / **`Ctrl+R`** | رندر / رندر مجدد Riser |
| **`Esc`** | لغو رندر در حال اجرا یا بستن پنجره‌های باز |
| **`A`** | باز / بسته کردن کشوی تنظیمات پیشرفته (`More ▾`) |
| **`Ctrl+O`** | انتخاب و جایگزینی فایل صوتی ورودی |
| **`1` تا `5`** | انتخاب سریع طول `1 / 2 / 4 / 8 / 16` میزان |

---

## ۵. مسیر فایل‌ها و ذخیره‌سازی پروژه
- **فایل‌های WAV خروجی (بدون overwrite):** به‌طور پیش‌فرض در `Documents\RiseIt\Exports\` (قابل تغییر در `Settings`). توصیه می‌شود مسیر خارج از **OneDrive** انتخاب کنید تا قفل همگام‌سازی پیش نیاید.
- **پریست‌های کاربری:** `Documents\RiseIt\Presets\` (فرمت JSON نسخه ۲).
- **تنظیمات سراسری:** `%APPDATA%\RiseIt\settings.json`.
- **ذخیره پروژه FL Studio (`.flp`):** سمپل ورودی به‌صورت **FLAC بدون افت کیفیت** (با حفظ headroom بالای `0 dBFS`) همراه با تمام پارامترها داخل خود پروژه ذخیره می‌شود؛ بنابراین حتی اگر فایل اصلی را جابه‌جا کنید، پروژه کامل باز می‌شود.

---

## ۶. ساخت مجدد از سورس روی ویندوز (اختیاری)
در صورت داشتن **Visual Studio 2022 (C++ Desktop)** و **CMake ≥ 3.24**:
```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build-windows.ps1 -RunTests -RunBench -RunPluginval -Install
```
*(برای نصب بدون ادمین، `-UserLocal` و برای ساخت نسخه مستقل `.exe`، `-Standalone` اضافه کنید.)*
