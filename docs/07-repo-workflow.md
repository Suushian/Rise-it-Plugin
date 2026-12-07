# 07 — Repository Workflow

## اطلاعات ریپوی متصل
- **آدرس:** `https://github.com/Suushian/Rise-it-Plugin`
- **وضعیت مطلوب (تصمیم کاربر):** **Private / استفاده شخصی غیرمنتشر** (`AD-09`)
- **وضعیت فعلی روی GitHub:** هنوز `Public` (`isPrivate: false`) — **پیش از commit کد JUCE باید به `Private` تغییر یابد.**
- **شاخه پیش‌فرض:** `main`
- **لایسنس:** Private / شخصی (بدون فایل `LICENSE` انتشار عمومی؛ کل حقوق محفوظ)

## استراتژی شاخه‌ها (Branches)

### الف) در نشست‌های عامل (Single-Branch Session — مدل فعال فعلی)
در محیط نشست فعلی (Arena)، هر نشست به **یک شاخه ثابت** متصل است و امکان ساخت، تغییر یا تغییر نام شاخه در طول نشست وجود ندارد:
- شاخه فعال فعلی: `arena/3608123c-rise-it-plugin` (منشعب از `main`).
- تمام کارهای نشست روی همین شاخه commit و به `origin arena/3608123c-rise-it-plugin` push می‌شوند.
- تفکیک فازها با **commitهای منظم و معنادار** و فایل‌های گزارش `docs/reports/phase-X.md` انجام می‌شود.
- پس از تأیید کاربر، تغییرات از طریق **Pull Request** به `main` merge می‌شوند.

### ب) در توسعه مستقل / چندشاخه‌ای آینده (خارج از نشست تک‌شاخه)
در صورت توسعه محلی یا باز کردن شاخه‌های جداگانه برای هر فاز:
- `main`: پایدار.
- `phase/0-bootstrap`
- `phase/1-dsp-core`
- `phase/2-fl-workflow`
- `phase/3-musicality`
- `phase/4-ui-polish`
- `phase/5-hardening`

## قرارداد Commitها
```text
docs: fix inconsistencies and add project baseline docs
ci: add windows-latest MSVC build workflow
feat(dsp): add offline render engine skeleton
feat(plugin): embed source audio in binary state container
fix(export): prevent overwrite via incremental versioning
test(fl): record drag-out spike results
```

## CI و Build خودکار (`AD-13`)
- به دلیل تفاوت محیط توسعه (Linux) با پلتفرم هدف (Windows x64 + MSVC + **FL Studio 26**)، یک workflow در `.github/workflows/` روی **`windows-latest`** تنظیم می‌شود تا:
  1. پروژه را با CMake + MSVC بسازد و تست‌های واحد را اجرا کند؛
  2. فایل `.vst3` را به‌عنوان artifact قابل دانلود برای تست کاربر در FL Studio 26 آماده کند؛
  3. در فاز ۵، در صورت امکان `pluginval` را نیز خودکار اجرا کند.
- **نکته سهمیه ریپوی Private:** در GitHub Actions، دقیقه‌های runner ویندوز روی ریپوی Private ضریب **۲×** مصرف دارند؛ بنابراین triggerها روی تغییر مسیرهای کد (`src/**`, `CMakeLists.txt`, `tests/**`) و اجرای دستی (`workflow_dispatch`) تنظیم می‌شوند تا تغییرات صرفاً مستندات سهمیه مصرف نکنند.

## گزارش‌ها
```text
docs/reports/
├─ phase-0.md
├─ phase-1.md
├─ phase-2.md
├─ phase-3.md
├─ phase-4.md
└─ phase-5.md
```

## قوانین ایمنی ریپو
- force-push به `main` انجام نشود.
- تاریخچه بازنویسی نشود مگر با درخواست صریح کاربر.
- **هرگز** secret، token، رمز عبور، مسیر خصوصی حساس یا **سمپل دارای کپی‌رایت** commit نشود.
- **پیش از commit کد وابسته به JUCE**، از تغییر وضعیت ریپو به **`Private`** در GitHub اطمینان حاصل شود (`AD-09`).
- dependencyهای بزرگ با `FetchContent` / submoduleهای pinned مدیریت شوند (نه کپی مستقیم در ریپو).
- build artifactها (`build/`, `*.vst3`, خروجی‌های تست بزرگ) در `.gitignore` قرار گیرند و commit نشوند.
- هر فاز با گزارش `docs/reports/phase-X.md` و وضعیت تست بسته شود.

## تحویل در صورت نبود دسترسی push
اگر در محیطی دسترسی نوشتن به ریپو وجود نداشته باشد:
- تغییرات در workspace ساخته می‌شوند.
- یک patch یا zip تمیز همراه با دستور اعمال تحویل داده می‌شود.
- گزارش فاز همچنان نوشته می‌شود.
