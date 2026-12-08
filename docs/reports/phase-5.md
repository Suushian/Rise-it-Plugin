# گزارش پایان فاز ۵ — پایداری، تست استرس، امضای شخصی `SUSHIAN` و بسته‌بندی نهایی `v1.0.0`

| فیلد | مقدار |
|---|---|
| **فاز** | فاز ۵ — پایداری، تست استرس، بسته‌بندی شخصی و تحویل نهایی (`docs/05-roadmap.md`) |
| **نسخه** | **`v1.0.0`** (`COMPANY_NAME`: **`SUSHIAN`**، VST3 FUID ثابت: `Rsit` / `Rst0`) |
| **تاریخ** | 2026-12-08 |
| **وضعیت کلی** | **`PARTIAL`** *(تمامی تست‌های خودکار، استرس، بنچمارک، ماتریس ۳۰ سناریویی و `pluginval v1.0.4` سطح ۵ روی Windows MSVC x64 **`PASS`** شدند؛ در انتظار تأیید عملی نهایی کاربر در FL Studio 26 و چک‌لیست save/load مکرر پیش از merge به `main`)* |
| **شاخه** | `arena/3608123c-rise-it-plugin` |
| **کامیت کد و پکیج** | `8de6b26` (`8de6b26537bb0ff4c374997d1fb3d5b8fdd2d6ad`) |
| **بیلد رسمی Windows CI** | [Run `#48028847790`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/48028847790) — Job `147348343872` — **`success`** در **`5m29s`** |
| **Artifact ویندوز (`x64`)** | [`RiseIt-Windows-x64-VST3`](https://github.com/Suushian/Rise-it-Plugin/actions/runs/48028847790/artifacts/16153177930) — ID **`16153177930`** (`4,961,567` بایت ≈ `4.73 MiB`، `/MT`) |

---

## ۱. خلاصه کارهای انجام‌شده

### الف) امضای شخصی **`SUSHIAN`** (درخواست اختصاصی کاربر)
- **گوشه پایین-راست رابط اصلی (`src/plugin/PluginEditor.cpp`):** نشان حکاکی‌شده مینیمال **`● BY SUSHIAN`** داخل نوار وضعیت تیره پایین (`statusRect_`) با فونت `Space Grotesk`، فاصله ایمن از دستگیره تغییر اندازه (`ResizableCornerComponent`) و برش خودکار پیش از متن وضعیت تا در پیام‌های خطای طولانی هم هرگز هم‌پوشانی رخ ندهد.
- **هدر پنجره `Settings` (`src/ui/SettingsOverlay.cpp`):** تگ شیشه‌ای **`SUSHIAN`** در کنار چیپ نسخه **`V1.0.0`**.
- **شناسنامه VST3 (`CMakeLists.txt` + `src/common/RiseItConfig.h`):** ثبت ثابت `kPluginAuthor = "SUSHIAN"` و `COMPANY_NAME "SUSHIAN"` برای نمایش در ستون `Vendor` داخل Plugin Manager نرم‌افزار FL Studio 26 — **بدون تغییر در VST3 FUID** *(در JUCE 9.0.6 از `Rsit` + `Rst0` ساخته می‌شود، بنابراین پروژه‌های ذخیره‌شده قبلی کاملاً سازگار می‌مانند)*.

### ب) نسخه‌گذاری **`v1.0.0`**
- ارتقای نسخه از `0.1.0` به **`1.0.0`** در `CMakeLists.txt` و `src/common/RiseItConfig.h` (منتقل‌شونده خودکار به هدر `Settings`، متادیتای JSON پریست‌ها و `state` پروژه).

### پ) مجموعه تست‌های استرس و پایداری فاز ۵ (`tests/test_phase5.cpp`)
۶ دسته تست جدید (`+5,675` assertion) با کامپایل سخت‌گیرانه (`-Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror` در Linux و MSVC Release در Windows CI):
1. **متادیتا و نسخه `v1.0.0`:** تأیید `kPluginName="RiseIt"`، `kPluginVersion="1.0.0"`، `kPluginAuthor="SUSHIAN"`، `RSIT v1` / `schema v2` و وجود `"pluginVersion": "1.0.0"` در خروجی JSON پریست‌ها.
2. **فایل‌های بزرگ و مرز محدودیت‌ها (`FR-06`, `NFR-05`):**
   - رد ایمن فایل‌های بزرگ‌تر از `50 MiB` (`kMaxSourceFileBytes + 1`) و طولانی‌تر از `60.0 s` (`61.0 s`) بدون کرش.
   - لود و رندر دقیق فایل **`60.0 s`** (`44.1 kHz` استریو) در حالت **`Stretch` (4 bar @ 128 BPM < 5 s)** و **`Tape` (16 bar @ 70 BPM ≈ 54.86 s)** با `truePeak <= -1.0 dBTP` و بدون NaN/Inf/Click.
3. **استرس لغو و رندر مجدد سریع (`RenderEngine`):** ارسال پیاپی **۲۰ job** (۱۹ job لغو/جایگزین‌شده + `cancelAll()` + یک job نهایی **Batch 3x** با خروجی WAV اتمی روی دیسک)، بررسی عدم وجود deadlock/race condition، تولید کامل هر ۳ فایل WAV و نبود هیچ فایل موقت `.tmp` جامانده.
4. **تغییر سریع پارامتر و Fuzzing (`sanitized()`):** **۲۵۰ تست خصمانه** با مقادیر `NaN`، `±Inf` و خارج از بازه + **۱۶ رندر کامل تصادفی** با پارامترهای تند (تا `level = 2.0x` روی limiter) — همگی `allFinite()` و `<= -1.0 dBTP`.
5. **دوام Save/Load مکرر `RSIT v1` و `SettingsManager`:** **۱۵ چرخه پیاپی** `pack → unpack → parsePresetJson` با payload صوتی `64 KiB`، تست رد ایمن فایل‌های ناقص/بریده‌شده و magic خراب، به علاوه ۵ چرخه ذخیره/بارگذاری `SettingsManager`.
6. **استرس هم‌زمانی Lock-Free روی `PreviewPlayer`:** اجرای **۱۲۰ تعویض/شروع/توقف سریع** از ترد UI هم‌زمان با اجرای مداوم `processAndMix()` روی ترد صوتی شبیه‌سازی‌شده (`512` سمپل، `48 kHz`) با صفر `NaN/Inf` و پاک‌سازی ایمن بافرهای بازنشسته (`collectRetired()`).

### ت) اسکریپت‌های Build/Install شخصی ویندوز و بسته تحویلی
- **`tools/build-windows.ps1` (جدید):** اسکریپت یک‌دستوره PowerShell (خالص ASCII سازگار با PowerShell 5.1) برای configure و ساخت Release `x64` با پشتیبانی از `-Clean`، `-Standalone`، `-RunTests`، `-RunBench`، `-RunPluginval`، `-Install` و `-UserLocal`.
- **`tools/install-vst3.ps1` (ارتقایافته):** افزودن `-UserLocal` (نصب در `%LOCALAPPDATA%\Programs\Common\VST3` بدون نیاز به دسترسی Administrator)، `-Uninstall`، تشخیص باز بودن `FL64.exe` برای جلوگیری از قفل فایل `.vst3`، راهنمای خطای دسترسی و چاپ حجم + **`SHA-256`**.
- **بسته‌بندی خودکار CI (`.github/workflows/windows-build.yml`):** فایل zip نهایی اکنون شامل تمام موارد زیر است:
  - `RiseIt.vst3` (نسخه `1.0.0`، `/MT` بدون وابستگی به VC++ Redistributable)
  - `install-vst3.ps1`
  - `USER-GUIDE.md` (کپی `docs/USER-GUIDE.md`)
  - `CHANGELOG.md`
  - `pluginval-report.txt`
  - `SHA256SUMS.txt`

### ث) مستندات نهایی
- **`CHANGELOG.md`:** تاریخچه کامل تغییرات `v1.0.0` و فازهای ۰ تا ۵.
- **`docs/USER-GUIDE.md`:** راهنمای کوتاه فارسی (نصب سیستمی/کاربری، ساخت اولین Riser، امکانات پیشرفته و Batch، میانبرها، مسیر فایل‌ها و ساخت از سورس).

---

## ۲. نتایج تست‌ها و بنچمارک (Windows MSVC x64 — CI `#48028847790`)

| بررسی | نتیجه | جزئیات |
|---|---|---|
| **Local `g++ 12.2.0` (`-Werror`)** | **`PASS`** | **`41/41`** test case — **`20,380/20,380`** assertion |
| **Pure-ASCII & Static Audit (`AD-11`)** | **`PASS`** | صفر کاراکتر غیر-ASCII در `PluginEditor.cpp`، `SettingsOverlay.cpp`، `test_phase5.cpp`، `build-windows.ps1`، `install-vst3.ps1` |
| **Windows MSVC x64 Release Build** | **`PASS`** | `/MT` static runtime — `0` خطا |
| **Windows CI `doctest` (شامل `test_phase5`)** | **`PASS`** | **`41/41`** test case — **`20,380/20,380`** assertion |
| **Windows CI `riseit_bench`** | **`PASS`** | **`16/16`** سناریو — **Peak RSS: `115.4 MB`** *(هدف `NFR-07`: `< 300 MB` — ۲.۶× حاشیه امن)* |
| **Windows CI `riseit_bench --matrix`** | **`PASS`** | **`30/30 PASS`** *(هدف: `>= 27/30`)* — Peak RSS: **`26.7 MB`** |
| **`pluginval v1.0.4` Strictness Level 5** | **`PASS`** | Audio processing, Plugin state, Editor, Automation, Bus layouts, `vst3 validator`: **`SUCCESS`** |

### شاخص‌های کلیدی زمان رندر و سقف True-Peak (`NFR-01`, `NFR-07`)
| سناریو | طول خروجی | زمان رندر | سرعت نسبی | True Peak | Peak RSS |
|---|---:|---:|---:|---:|---:|
| `1s src \| 4 bar @ 128 \| Stretch \| 48k \| +12st` | `7.50 s` | **`184.4 ms`** | `40.7x` | `-5.23 dBTP` | `41.8 MB` |
| `1s src \| 4 bar @ 128 \| Tape \| 48k \| +12st` | `7.50 s` | **`111.9 ms`** | `67.0x` | `-4.47 dBTP` | `41.8 MB` |
| `60s src \| 4 bar @ 128 \| Stretch \| 48k \| +12st` | `7.50 s` | **`203.0 ms`** | `36.9x` | `-5.70 dBTP` | `69.8 MB` |
| `60s src \| 16 bar @ 70 \| Stretch \| 48k \| +12st` | `54.86 s` | **`1,351.7 ms`** | `40.6x` | `-4.20 dBTP` | `115.4 MB` |
| `60s src \| 16 bar @ 70 \| Tape \| 48k \| +24st` | `54.86 s` | **`812.5 ms`** | `67.5x` | `-4.18 dBTP` | `115.4 MB` |
| `4s hot \| 4 bar @ 128 \| Stretch \| limit` | `7.50 s` | **`190.1 ms`** | `39.5x` | **`-1.06 dBTP`** | `115.4 MB` |
| `Preset: Vocal Lift (4 bar @ 128)` | `9.30 s` | **`283.2 ms`** | `32.8x` | `-6.75 dBTP` | `115.4 MB` |
| `Preset: Drum Roll 1/64 (4 bar @ 174)` | `5.52 s` | **`219.3 ms`** | `25.2x` | `-5.01 dBTP` | `115.4 MB` |
| `Preset: Air Wash Ring (8 bar @ 124)` | `17.98 s` | **`673.0 ms`** | `26.7x` | `-6.62 dBTP` | `115.4 MB` |
| `Preset: Hyper Tape +24 (4 bar @ 150)` | `6.40 s` | **`265.6 ms`** | `24.1x` | `-5.90 dBTP` | `115.4 MB` |

*(تمامی سناریوهای `4 bar @ 128 BPM` بین **۰.۱۱ تا ۰.۲۸ ثانیه** رندر می‌شوند — بیش از **۱۷× تا ۴۴× سریع‌تر** از سقف `5.0 s` در `NFR-01`!)*

---

## ۳. محدودیت‌های شناخته‌شده (`Known Limitations`)
1. **عدم وجود Host Automation (مطابق طراحی `AD-07`):** پلاگین به‌عنوان ابزار رندر آفلاین دارای `0` پارامتر اتوماسیون میزبان است؛ تمام تغییرات منحنی داخل خود RiseIt اعمال و به WAV 24-bit تبدیل می‌شوند.
2. **سقف سمپل ورودی (`FR-06`):** حداکثر طول **`60.0 s`** و حداکثر حجم **`50 MiB`**؛ فایل‌های بزرگ‌تر با پیام واضح رد می‌شوند.
3. **وضعیت ریپو (`Public`):** به دلیل خطای `HTTP 403` در API دسترسی تغییر visibility، ریپو طبق تأیید کاربر `Public` باقی مانده است (در صورت تمایل کاربر می‌تواند از تنظیمات وب GitHub آن را Private کند).
4. **هشدار غیرمسدودکننده Node.js 20 در GitHub Actions:** اکشن‌های `actions/*@v4` یک اعلان deprecation نمایش می‌دهند ولی به‌صورت خودکار روی Node.js 24 اجرا و `PASS` می‌شوند.
5. **همگام‌سازی OneDrive:** اگر پوشه Export داخل OneDrive باشد، ممکن است هنگام نوشتن فایل موقت تأخیر ایجاد شود؛ در `Settings` هشدار خودکار نمایش داده می‌شود و مسیر محلی توصیه می‌گردد.

---

## ۴. چک‌لیست تست نهایی کاربر در FL Studio 26 (پیش از Merge نهایی)
- [ ] دانلود و extract بسته `RiseIt-Windows-x64-VST3` (ID **`16153177930`**) و نصب با `install-vst3.ps1` (یا `-UserLocal`) در حالی که FL Studio بسته است.
- [ ] تأیید نمایش **`RiseIt`** با Vendor: **`SUSHIAN`** و Version: **`1.0.0`** در Plugin Manager.
- [ ] بررسی ظاهر امضای **`● BY SUSHIAN`** در گوشه پایین-راست صفحه اصلی (بدون تداخل با متن وضعیت و تغییر اندازه پنجره) و تگ **`SUSHIAN` + `V1.0.0`** در هدر `Settings`.
- [ ] باز کردن یک پروژه ذخیره‌شده قبلی (از فاز ۴) و تأیید سازگاری کامل VST3 و بازیابی سمپل/پارامترها.
- [ ] انجام **۳ بار Save / Close / Reopen** پروژه `.flp` شامل سمپل لودشده و پریست تغییریافته، و تأیید سلامت بازیابی + رندر مجدد + درگ به Playlist.
- [ ] تست کوتاه cancel وسط رندر یک فایل بزرگ (یا `Batch 5x` روی `16 bar`) و رندر مجدد بدون مشکل.

---

## ۵. اقدام بعدی
پس از تأیید شما در FL Studio 26:
1. تغییر وضعیت `docs/reports/phase-5.md`، `README.md` و `docs/05-roadmap.md` به **`PASS`**.
2. باز کردن و ادغام نهایی **PR #7** به `main` (و در صورت تمایل ساخت GitHub Release `v1.0.0` همراه با فایل آماده نصب).
