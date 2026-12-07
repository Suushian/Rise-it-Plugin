# RiserForge — مستندات پروژه

> **نام کاری:** **RiserForge** (نام ریپو: `Rise-it-Plugin` — نام نهایی قابل تغییر، رک. [docs/09-open-questions.md](docs/09-open-questions.md))  
> **ریپو:** `https://github.com/Suushian/Rise-it-Plugin` (وضعیت فعلی: **Public**، بدون فایل `LICENSE`)  
> **وضعیت:** **مستندات بازبینی و در ریپو ثبت شده است / آماده شروع فاز ۰**. هنوز سورس پلاگین نوشته نشده است.

## هدف محصول
یک پلاگین **VST3** برای **FL Studio** (Windows x64) که از یک لوپ یا سمپل ورودی، Riser آماده‌ی استفاده بسازد و خروجی WAV 24-bit را بتوان مستقیم به Playlist درگ کرد.

دو اصل غیرقابل‌مذاکره:
1. **کاربردی بودن در اکثر پروژه‌ها**: پوشش سناریوهای رایج، خروجی تمیز، sync با تمپو، presetهای متنوع، و workflow سریع.
2. **ظاهر مینیمال و حرفه‌ای**: یک صفحه‌ی خلوت با متن‌های انگلیسی یکدست، کنترل‌های محدود اما مؤثر، و بدون شلوغی بصری.

## دامنه فعلی
- استفاده شخصی، بدون انتشار تجاری/عمومی برنامه‌ریزی‌شده *(توجه: به دلیل Public بودن ریپوی فعلی، تعیین مسیر لایسنس JUCE پیش از افزودن کد وابسته به JUCE الزامی است؛ رک. `AD-09`)*.
- مسیر فنی A: **JUCE / C++ / VST3** (فرض اولیه: VST3 Effect با audio pass-through).
- پردازش اصلی: **رندر آفلاین** در worker thread + پخش **preview**، نه افکت real-time روی کل میکس.
- خروجی: **WAV 24-bit** پایدار، بدون overwrite و قابل drag به FL Studio.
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
| [docs/decisions.md](docs/decisions.md) | تصمیم‌های معماری ثبت‌شده (`AD-01` تا `AD-15`) |

## اقدام بعدی
1. پاسخ به سؤال‌های باز در [docs/09-open-questions.md](docs/09-open-questions.md) — به‌ویژه **وضعیت Public/Private ریپو و لایسنس JUCE**.
2. شروع **فاز ۰** طبق [docs/05-roadmap.md](docs/05-roadmap.md): ساخت اسکلت CMake/JUCE، راه‌اندازی CI ویندوز، و اجرای spike حیاتی drag-out روی FL Studio واقعی کاربر.
3. ثبت گزارش پایان هر فاز در `docs/reports/phase-X.md` طبق [docs/08-report-template.md](docs/08-report-template.md).
