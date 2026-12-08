# RiseIt — مستندات پروژه

> **نام محصول:** **RiseIt** (ریپو: `Rise-it-Plugin` — نهایی‌شده، رک. `AD-16`)  
> **ریپو:** `https://github.com/Suushian/Rise-it-Plugin`  
> **سیستم و میزبان هدف:** **Windows 11 x64** + **FL Studio 26**  
> **وضعیت:** **فاز ۰ تا فاز ۴ تکمیل‌شده (`PASS`) — فاز ۵ (`v1.0.0` + امضای `SUSHIAN`) اجرا و در Windows CI پاس شده (`PARTIAL` — در انتظار تأیید نهایی در FL Studio 26)**. نسخه `1.0.0` شامل نشان **`BY SUSHIAN`** در گوشه پایین-راست و هدر `Settings`، تست‌های استرس فاز ۵ (**`41/41`**، **`20,380/20,380`** assertion)، بنچمارک (`16/16`، `Peak RSS: 115.4 MB`)، ماتریس ۳۰ سناریویی (`30/30 PASS`)، `pluginval v1.0.4` سطح ۵، اسکریپت‌های `build-windows.ps1` و `install-vst3.ps1`، `CHANGELOG.md` و `docs/USER-GUIDE.md` آماده آزمایش است.

## هدف محصول
یک پلاگین **VST3** برای **FL Studio 26** (Windows x64) که از یک لوپ یا سمپل ورودی، Riser آماده‌ی استفاده (تکی یا **Batch Variation** با ۳/۵ واریاسیون) بسازد و خروجی WAV 24-bit را بتوان مستقیم به Playlist درگ کرد.

دو اصل غیرقابل‌مذاکره:
1. **کاربردی بودن در اکثر پروژه‌ها**: پوشش سناریوهای رایج، خروجی تمیز، sync با تمپو، presetهای متنوع، Batch Variation و workflow سریع.
2. **ظاهر مینیمال و حرفه‌ای**: یک صفحه‌ی خلوت با متن‌های انگلیسی یکدست، کنترل‌های محدود اما مؤثر، و بدون شلوغی بصری.

## دامنه فعلی
- استفاده کاملاً شخصی و **Private**، بدون انتشار عمومی/تجاری *(اقدام الزامی پیش از commit کد JUCE: تغییر وضعیت ریپو از `Public` به `Private`؛ رک. `AD-09`)*.
- مسیر فنی A: **JUCE / C++ / VST3** (فرض اولیه: VST3 Effect با audio pass-through).
- پردازش اصلی: **رندر آفلاین** در worker thread + پخش **preview**، نه افکت real-time روی کل میکس.
- خروجی: **WAV 24-bit** پایدار، بدون overwrite و قابل drag (تکی و Batch) به FL Studio 26.
- مدل ساخت (Build): توسعه کد و تست‌های واحد C++ در محیط توسعه، و ساخت رسمی `.vst3` ویندوز با **CMake + MSVC** (از طریق **GitHub Actions `windows-latest`** یا سیستم ویندوز کاربر).

## فهرست مستندات
| فایل | موضوع |
|---|---|
| [docs/00-product-brief.md](docs/00-product-brief.md) | مسئله، کاربر، اهداف، غیرهدف‌ها و محدودیت‌ها |
| [docs/01-requirements.md](docs/01-requirements.md) | نیازمندی‌های عملکردی/غیرعملکردی و معیار پذیرش v1 |
| [docs/02-architecture.md](docs/02-architecture.md) | معماری فنی، ماژول‌ها، threadها، state باینری، خروجی و CI |
| [docs/03-dsp-spec.md](docs/03-dsp-spec.md) | زنجیره DSP، ترتیب Cut/Ring، منحنی‌ها، Stretch/Tape، Stutter و Safety |
| [docs/04-ux-spec.md](docs/04-ux-spec.md) | طراحی رابط مینیمال، کنترل‌ها، زبان UI، stateها و دسترسی‌پذیری |
| [docs/05-roadmap.md](docs/05-roadmap.md) | فازبندی اجرا (فاز ۰ تا ۵)، خروجی و شرط پایان هر فاز |
| [docs/06-test-plan.md](docs/06-test-plan.md) | تست خودکار/دستی، تست شنیداری و ماتریس پوشش ۹۰٪ (۳۰ سناریو) |
| [docs/07-repo-workflow.md](docs/07-repo-workflow.md) | وضعیت ریپو، استراتژی branch، قرارداد commit، CI و گزارش‌ها |
| [docs/08-report-template.md](docs/08-report-template.md) | قالب گزارش پایان هر فاز (`docs/reports/phase-X.md`) |
| [docs/09-open-questions.md](docs/09-open-questions.md) | سؤال‌های باز، موارد مشخص‌شده و فرض‌های موقت |
| [docs/decisions.md](docs/decisions.md) | تصمیم‌های معماری ثبت‌شده (`AD-01` تا `AD-18`) |
| [docs/BUILD.md](docs/BUILD.md) | راهنمای Build، نصب `.vst3` و چک‌لیست تست دستی |
| [docs/USER-GUIDE.md](docs/USER-GUIDE.md) | راهنمای کوتاه استفاده شخصی از `RiseIt v1.0.0 (by SUSHIAN)` |
| [CHANGELOG.md](CHANGELOG.md) | تاریخچه تغییرات نسخه `1.0.0` و فازهای ۰ تا ۵ |
| [docs/reports/phase-0.md](docs/reports/phase-0.md) | گزارش نهایی فاز ۰ (`PASS`) |
| [docs/reports/phase-1.md](docs/reports/phase-1.md) | گزارش نهایی فاز ۱ (`PASS` — موتور DSP آفلاین و benchmark) |
| [docs/reports/phase-2.md](docs/reports/phase-2.md) | گزارش نهایی فاز ۲ (`PASS` — اتصال VST3، FLAC state، Preview و تأیید FL Studio 26) |
| [docs/reports/phase-3.md](docs/reports/phase-3.md) | گزارش نهایی فاز ۳ (`PASS` — Stutter/Noise/Space/Width، ۱۲ preset، ماتریس `30/30` و تأیید FL Studio 26) |
| [docs/reports/phase-4.md](docs/reports/phase-4.md) | گزارش نهایی فاز ۴ (`PASS` — چیدمان مداری v4.3، فونت‌های داخلی، `VBlank`، ۱۱۲ preset یکتا، Tooltip/Settings هم‌تم و تأیید FL Studio 26) |
| [docs/reports/phase-5.md](docs/reports/phase-5.md) | گزارش فاز ۵ (`PARTIAL` — `v1.0.0`، امضای `SUSHIAN`، تست استرس `41/41`، بسته‌بندی ویندوز؛ در انتظار تأیید FL Studio 26) |

## اقدام بعدی
1. تست نهایی بسته `RiseIt-Windows-x64-VST3` (`v1.0.0`، CI `#48028847790` / Artifact `16153177930`) در **FL Studio 26** طبق چک‌لیست [docs/reports/phase-5.md](docs/reports/phase-5.md).
2. پس از تأیید کاربر: نهایی‌سازی گزارش فاز ۵ (`PASS`) و merge به `main`.
