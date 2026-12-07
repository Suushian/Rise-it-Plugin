# Build & Phase 0 Spike Guide — RiseIt

## ۱. دریافت فایل `.vst3` آماده از GitHub Actions (ساده‌ترین روش)
1. در GitHub به تب **Actions** بروید و آخرین اجرای موفق **Windows x64 VST3 Build** را باز کنید.
2. فایل artifact با نام **`RiseIt-Windows-x64-VST3`** را دانلود و از حالت zip خارج کنید.
3. داخل پوشه، **`RiseIt.vst3`** و اسکریپت **`install-vst3.ps1`** وجود دارد.
4. برای نصب در مسیر استاندارد (`C:\Program Files\Common Files\VST3`)، PowerShell را **به‌صورت Administrator** باز کرده و اجرا کنید:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1
   ```
   *(برای مسیر سفارشی: `-Destination "D:\MyPlugins\VST3"`)*

## ۲. Build محلی روی Windows x64 (MSVC + CMake)
پیش‌نیازها:
- **Windows 10/11 x64**
- **Visual Studio 2022** (یا جدیدتر) با workload `Desktop development with C++`
- **CMake 3.24+**
- دسترسی اینترنت در اولین اجرا برای دانلود آرشیوهای pinned (`cmake/Dependencies.cmake`)

دستورات:
```powershell
cmake -S . -B build -A x64 `
  -DRISEIT_BUILD_PLUGIN=ON `
  -DRISEIT_BUILD_TESTS=ON `
  -DRISEIT_FETCH_SIGNALSMITH=ON

cmake --build build --config Release --target RiseIt_VST3 riseit_tests --parallel
ctest --test-dir build -C Release --output-on-failure
```
خروجی: `build\RiseIt_artefacts\Release\VST3\RiseIt.vst3`

*(اختیاری: برای ساخت نسخه Standalone جهت تست خارج از FL Studio، فلگ `-DRISEIT_BUILD_STANDALONE=ON` را اضافه کنید.)*

## ۳. تست واحد خالص C++ روی Linux (بدون JUCE)
```bash
cmake -S . -B build-linux \
  -DRISEIT_BUILD_PLUGIN=OFF \
  -DRISEIT_BUILD_TESTS=ON \
  -DRISEIT_FETCH_SIGNALSMITH=ON
cmake --build build-linux --parallel
ctest --test-dir build-linux --output-on-failure
```

## ۴. چک‌لیست تست دستی فاز ۰ در FL Studio 26
1. **Scan و Load:** در `FL Studio 26 → Options → Manage plugins → Find installed plugins` پلاگین **RiseIt** (دسته `Fx / Tools`) را اسکن کرده و روی یک اسلات **Mixer** بارگذاری کنید.
2. **Pass-through و BPM:** یک صدا از کانال Mixer عبور دهید (نباید قطع شود) و بررسی کنید BPM و time signature پروژه در هدر پلاگین با برچسب `[Host]` نمایش داده شود.
3. **Drag-in از Windows Explorer:** یک فایل `WAV` یا `AIFF` را از Windows Explorer داخل کادر بالای پلاگین بکشید (و یک‌بار هم با `Browse...` تست کنید). باید `PASS` و مشخصات سمپل ثبت شود.
4. **تولید فایل‌های Spike:** طول `4 bars` را انتخاب کرده و روی **`Generate Spike WAVs`** بزنید. فایل‌ها در `Documents\RiseIt\Exports\Phase0Spike` نوشته می‌شوند.
5. **Drag-out تکی:** کارت **`Drag 1 WAV to Playlist`** را به فضای خالی Playlist و روی Track label بکشید. بررسی کنید clip دقیقاً ۴ bar روی grid بیفتد و بدون click پخش شود.
6. **Drag-out چندتایی (Batch):** کارت **`Drag 3 WAVs to Playlist (Batch)`** را روی Playlist بکشید. بررسی کنید آیا هر ۳ فایل هم‌زمان وارد Playlist می‌شوند یا فقط ۱ فایل (در حالت دوم، دکمه‌های `Drag Var #1/#2/#3` و `Reveal in Explorer` را تست کنید).
7. **Stale & Versioning:** BPM پروژه را تغییر دهید؛ باید badge نارنجی `RE-RENDER REQUIRED` ظاهر و دکمه‌های Drag غیرفعال شوند. مجدد `Generate Spike WAVs` را بزنید و مطمئن شوید فایل قبلی overwrite نشده (`v02` ساخته شده) و خطای قفل فایل رخ نداده است.
8. **Save/Load:** طول را روی `2 bars` بگذارید، پروژه `.flp` را ذخیره کرده و دوباره باز کنید؛ باید `2 bars` حفظ شده باشد.
9. **ارسال گزارش:** دکمه **`Copy Spike Log`** را بزنید و متن کپی‌شده را همراه با نتیجه موارد بالا ارسال کنید تا `docs/reports/phase-0.md` تکمیل شود.

## ۵. نسخه‌های Dependencyهای Pinned (`cmake/Dependencies.cmake`)
| کتابخانه | نسخه / Tag | Commit SHA | لایسنس |
|---|---|---|---|
| **JUCE** | `9.0.6` | `654bdbc7a9db0dae90849b44abe91f339e9f0768` | استفاده شخصی Private (`AD-09`) |
| **Signalsmith Stretch** | `1.4.0` | `a670068d9aeb64913331d5cc29337b19a457a7df` | MIT |
| **Signalsmith Linear** | `0.6.4` | `de55e6a50ffcf6f8f43f649692d94691c7025151` | MIT |
| **doctest** | `v2.5.3` | `2d0a9359a60c51affe2a9bebb1be1dca47868151` | MIT |
