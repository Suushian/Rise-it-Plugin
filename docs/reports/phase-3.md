# Phase 3 Report — RiseIt

## خلاصه
- **فاز:** فاز ۳ — کاربردی‌سازی موزیکال و presetها (`docs/05-roadmap.md`)
- **تاریخ:** `2026-12-07`
- **branch:** `arena/3608123c-rise-it-plugin`
- **commit اصلی کد:** `0f8ce4b` (`0f8ce4b13e7d901cbdc27be352ea4be844dbf45c`) — افزودن ۴ لاین DSP جدید (`StutterLane`, `NoiseLane`, `SpaceLane`, `WidthLane`)، کتابخانه ۱۲ preset کارخانه‌ای + ذخیره/بارگذاری JSON کاربر (`PresetLibrary`)، بهبود واریاسیون‌های Batch (`1x/3x/5x` قطعی با `SplitMix64`)، اسکیما `schemaVersion = 2` با سازگاری کامل روبه‌عقب `v1 → v2`، رابط کاربری کامل فاز ۳ (`820x548` / `820x702`، کاملاً pure-ASCII انگلیسی)، تست‌های `tests/test_phase3.cpp` و ماتریس ۳۰ سناریویی در `tools/riseit_bench.cpp --matrix`.
- **Pull Request:** PR #5 (`arena/3608123c-rise-it-plugin` → `main`)
- **CI (Windows MSVC x64):** Run **`#47824160243`** (`success` در `5m49s`، Job `146646023241`)، آرتیفکت **`RiseIt-Windows-x64-VST3`** (ID: **`16062960035`**، `4,512,707` بایت ≈ `4.30 MiB`، `/MT`).
- **وضعیت کلی:** **`PASS`** *(تمامی بررسی‌های خودکار — کامپایل strict روی Linux GCC و Windows MSVC، **`29/29`** test case / **`9495/9495`** assertion در `doctest`، بنچمارک **`16/16`**، ماتریس **`30/30 PASS`** در هر دو سیستم‌عامل، **`pluginval v1.0.4` سطح ۵** — و **تست دستی در FL Studio 26 روی Windows 11 x64 توسط کاربر** با موفقیت کامل **`PASS`** شدند).*

> یادداشت: اجرای CI پس از merge PR #4 فاز ۲ روی `main` (**`#47818711887`**، commit `ad9c305`) نیز با وضعیت **`success`** تکمیل شد.

## محیط تست
- **محیط توسعه / تست واحد (Linux):** Debian 12 x86_64، `g++ 12.2.0` (`-std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror -pthread`).
- **CI Build (Windows):** GitHub Actions `windows-latest`، Visual Studio x64 / MSVC (`/W4 /permissive- /utf-8 /MT`، Release)، Run **`#47824160243`** (`https://github.com/Suushian/Rise-it-Plugin/actions/runs/47824160243`).
- **وابستگی‌های پین‌شده:** `JUCE 9.0.6` (`654bdbc7`)، `signalsmith-stretch 1.4.0` (`a670068d`)، `signalsmith-linear 0.6.4` (`de55e6a5`)، `doctest v2.5.3` (`2d0a9359`) (`AD-18`).
- **سیستم هدف کاربر:** **Windows 11 x64 + FL Studio 26** — تأییدشده توسط کاربر (`2026-12-07`: «همه چیز درست بود و کار میکرد تا جایی که من استفاده کردم و مشکلی وجود نداشت»).

## کارهای انجام‌شده

### ۱. چهار لاین DSP جدید و تکمیل زنجیره سیگنال (`docs/03-dsp-spec.md`)
زنجیره کامل آفلاین در `src/dsp/RenderEngine.cpp`:
`Trim → Input DC removal → Loop/extend (xfade / Tape speed integral) → Stretch/Tape pitch (latency compensated) → Stutter → Filter (Cytomic SVF HP/LP + Resonance) → Noise layer (dedicated sweep SVF) → Dry Amp + fade-in → Dry Gate on bar line (Cut/Ring) → Space (Hadamard FDN reverb + tempo-synced ping-pong delay) → Width (M/S + 24 dB/oct Side HPF ~120 Hz + mono-safety guard) → Final End (Cut micro-fade after Space/Width | Ring smooth end fade-out) → Safety (DC, edge fades, -1.0 dBTP 4x OS downward-only limiter, auto-muted TPDF dither) → 24-bit WAV`

- **`StutterLane` (`src/dsp/StutterLane.{h,cpp}` — `FR-10`, `FR-11`):**
  - جدول زمانی پله‌ای کوانتایزشده روی گرید BPM (`Off / 1/4 / 1/8 / 1/16 / 1/32 / 1/64`) بدون دریفت.
  - دو حالت منبع: **`Moving`** (حرکت روی صوت در طول build با محافظ هوشمند transient برای جلوگیری از قفل شدن روی سکوت بین ضرب‌ها در تقسیمات سریع `>= 1/16`) و **`Frozen`** (اسنپ یک anchor به قوی‌ترین transient نزدیک `stutterFrozenPos`).
  - crossfade کسینوسی برابر-انرژی با سقف اکید **`≤ 25%` طول اسلایس** (شامل `1/64 @ 174 BPM ≈ 21.5 ms` و حتی تست استرس `400 BPM`).
- **`NoiseLane` (`src/dsp/NoiseLane.{h,cpp}` — `FR-14`, `AD-16`):**
  - تولید قطعی نویز **White** و **Pink** (فیلتر Paul Kellet با شیب `-3 dB/oct`) با `SplitMix64` (استفاده از seed مستقل برای تکرارپذیری کامل و تنوع در Batch).
  - فیلتر sweep اختصاصی **بعد از** فیلتر منبع (SVF HP + BP/LP همراه با منحنی rise) و تراز پیش‌فرض ملایم و کنترل‌شده.
- **`SpaceLane` (`src/dsp/SpaceLane.{h,cpp}` — `FR-15`, `AD-10`):**
  - ریورب ۸خطه **Hadamard FDN** استریو با damping فرکانس بالا و pre-delay کنترل‌شده + دیلی **ping-pong همگام با تمپو** (`1/8`, `1/8 dotted`, `1/4`, `feedback ≤ 0.78`).
  - اعمال wet روبه‌افزایش همراه با منحنی rise و **جداسازی کامل `Dry Gate` (`AD-10`)**: در حالت `Ring` صوت خشک روی خط میزان micro-fade و صفر-پد می‌شود اما tail ریورب و اکوهای دیلی به‌صورت طبیعی در طول `tailSec` (`0.5–4.0 s`) ادامه می‌یابند؛ در حالت `Cut` پس از `Space` و `Width` یک micro-fade دقیق روی خط میزان اجرا شده و هیچ tail اضافه‌ای خارج نمی‌شود.
- **`WidthLane` (`src/dsp/WidthLane.{h,cpp}` — `FR-16`):**
  - گسترش M/S از `widthStart` (نزدیک مونو) به `widthEnd` + lift عمودبرهم (orthogonal all-pass decorrelation) ملایم برای منابع کاملاً مونو.
  - فیلتر بالاگذر کانال Side با شیب **`24 dB/oct` در `~120 Hz`** (قابل تنظیم `lowEndMonoSafety` و `lowEndMonoHz`).
  - **گارد تطبیقی سازگاری مونو (Mono-Compatibility Guard):** در منابع بسیار عریض و غیرهمبسته (مانند unison supersaw)، از بوست بیش از حد کانال Side نسبت به Mid جلوگیری می‌کند تا همبستگی فاز استریو مثبت و پایدار بماند.
  - حفظ کامل سکوت انتهایی صفر (بدون شکستن قرارداد `test_dsp.cpp` برای حالت `space == 0`).

### ۲. کتابخانه ۱۲ Preset کارخانه‌ای + Preset کاربر (`src/dsp/PresetLibrary.{h,cpp}` — `FR-21`, `FR-43`)
۱۰ preset الزامی نقشه راه + ۲ preset کاربردی اضافه، همراه با ذخیره/بارگذاری اتمیک JSON در `%APPDATA%/RiseIt/Presets` (پشتیبانی مسیرهای Unicode با `u8string()` و مهاجرت خودکار `schemaVersion 1 → 2`):

| # | نام Preset | نوع | Mode | End | Pitch (st) | ویژگی کلیدی |
|---|-----------|-----|------|-----|------------|-------------|
| 1 | `Vocal Lift` *(پیش‌فرض شروع)* | الزامی | Stretch | Ring (`1.8s`) | `0 → +12` | صعود هوایی وکال با ریورب شفاف و گشایش عرض |
| 2 | `Lead Rise` | الزامی | Stretch | Cut | `0 → +12` | sweep رزونانس‌دار سینث + دیلی `1/8d` و ریورب |
| 3 | `Drum Roll` | الزامی | Stretch | Cut | `0 → +5` | stutter پله‌ای `Moving` تا `1/64` با محافظ transient |
| 4 | `Tape Up` | الزامی | Tape | Cut | `0 → +12` | شتاب کلاسیک سرعت و pitch متصل |
| 5 | `Air Wash` | الزامی | Stretch | Ring (`2.5s`) | `0 → +7` | بافت اتمسفریک و دم ریورب عمیق |
| 6 | `Dark Tension` | الزامی | Stretch | Cut | `-5 → +7` | صعود تاخیری تیره با پالس `1/16` و دیلی |
| 7 | `Wide Bloom` | الزامی | Stretch | Ring (`2.0s`) | `0 → +12` | بازشدن تدریجی مونو به استریوی عریض (`120 Hz` مونو) |
| 8 | `Snare Build` | الزامی | Stretch | Cut | `0 → +7` | رول اسنیر `Frozen` تا `1/64` با پانچ بالا |
| 9 | `Noise Climb` | الزامی | Stretch | Ring (`1.4s`) | `0 → +12` | لایه نویز سفید فیلترشده روی منبع اصلی |
| 10 | `Subtle Transition` | الزامی | Stretch | Ring (`1.0s`) | `0 → +4` | انتقال ملایم و شفاف برای پاساژ و full-mix |
| 11 | `Hyper Tape` | اضافه | Tape | Cut | `0 → +24` | صعود جت تیپ ۲ اکتاو برای DnB / Dubstep |
| 12 | `Trap Chopper` | اضافه | Stretch | Ring (`1.2s`) | `0 → +7` | چاپر `Frozen` ریتمیک با دیلی `1/8d` |

### ۳. واریاسیون Batch، State v2 و رابط کاربری فاز ۳
- **`makeBatchVariation()` (`src/dsp/DspParams.h` — `AD-15`, `AD-17`):** تولید `1 / 3 / 5` واریاسیون قطعی و متفاوت از روی `(seed, index)` با `SplitMix64` (واریاسیون `#1` دقیقاً همان تنظیم اصلی است؛ `#2..#5` تغییرات موزیکال کنترل‌شده روی bend، فیلتر، stutter anchor، نویز و فضا دارند).
- **State `RSIT` v1 با JSON `schemaVersion = 2` (`src/common/RiseItConfig.h`, `src/plugin/PluginProcessor.{h,cpp}`):** ذخیره کامل پارامترهای فاز ۳ + `presetName` و `presetModified`، با بازیابی بدون خطای پروژه‌های ذخیره‌شده با `schemaVersion = 1` (فاز ۲). مقداردهی اولیه پلاگین روی **`Vocal Lift`**.
- **رابط کاربری فاز ۳ (`src/plugin/PluginEditor.{h,cpp}` — `AD-11`, pure ASCII، `820x548` بسته / `820x702` باز):**
  - هدر: منوی **`Preset`** (۱۲ preset کارخانه‌ای + presetهای کاربر + `Save Preset...` / `Load Preset...` ناهمزمان، نمایش `*` برای preset ویرایش‌شده از طریق `setTextWhenNothingSelected()`) + `BPM` / `Sync` / چرخ‌دنده `Settings`.
  - ۴ سوییچ سطح اول (`docs/04-ux-spec.md`): `Bars (1/2/4/8/16)`، `Mode (Stretch/Tape)`، `End (Cut/Ring + Tail)`، `Noise (Off/On)`.
  - ۷ ماکروی سطح اول: نوار `Intensity` + ۶ ناب `MacroKnob` (`Pitch`, `Stutter`, `Filter`, `Space`, `Width`, `Level`).
  - نوار `[Advanced]` + `Batch 1x / 3x / 5x`.
  - کشوی `Advanced` سه‌ردیفه: منحنی (`Curve`, `Bend`, `Seed` + `Rand`)، فیلتر (`HP/LP Start-End`, `Resonance`)، نویز (`White/Pink`, `Amount`)، فضا (`Rev/Dly Balance`, `Decay`, `Delay Div`, `Feedback`)، استاتر (`Moving/Frozen`, `Max Rate`) و عرض (`Mono Safe 120 Hz`).
  - فراخوانی `setSize()` در انتهای constructor (مطابق درس‌آموخته `9549d47` در FL Studio 26).

### ۴. اصلاحات DSP پس از اجرای اول ماتریس ۳۰ سناریویی
در اولین اجرای ماتریس ۳۰ سناریویی، **۲۴/۳۰** (تست واحد) و **۲۶/۳۰** (بنچمارک تمام‌طول) قبول شدند و دو ایراد واقعی و موزیکال کشف و برطرف شد:
1. **`Drum Roll` (`StutterLane` حالت `Moving`):** در لوپ‌های درام خلوت، تقسیمات سریع `1/32–1/64` گاهی روی فاصله ساکت بین ضرب‌ها قفل می‌کردند (`rise ≈ 1.3x–1.6x` و در تست ۲میزانه `q4 < q1`). با افزودن محافظ هوشمند **quiet-gap transient lookback** برای `divisor >= 16` در `StutterLane.cpp` و تنظیم `hpEndHz` از `680` به `420 Hz` و `ampStartGain` از `0.18` به `0.10` در `Drum Roll`، رشد انرژی به **`6.1x – 8.1x`** ارتقا یافت.
2. **همبستگی منفی در سینث‌های بسیار عریض (`WidthLane`):** روی `makeSynthStab` (supersaw غیرهمبسته با `corr ≈ 0.0`)، ضرب کانال Side در `1.75x` همبستگی را به **`-0.06` تا `-0.16`** می‌رساند. با افزودن گارد تطبیقی `safeMaxEnd = clamp(0.82 / naturalRatio, 0.72, 2.0)` در `WidthLane.cpp` (وقتی `lowEndMonoSafety` فعال است و `midRms > 0.15 * sideRms`)، همه سناریوهای سینث به **`+0.22` تا `+0.35`** (عریض و کاملاً ایمن در مونو) رسیدند.

پس از این دو اصلاح، ماتریس روی **هر دو سیستم‌عامل Linux GCC و Windows MSVC به `30/30 PASS`** رسید.

## نتایج تست‌ها و بنچمارک

### ۱. تست واحد (`doctest v2.5.3`)
- **Linux GCC 12.2.0 (`-Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Werror`):** **`29/29`** test case، **`9495/9495`** assertion، `0` warning — **`PASS`**
- **Windows MSVC x64 Release (CI `#47824160243`):** **`29/29`** test case، **`9495/9495`** assertion — **`PASS`**
- پوشش تست‌های جدید (`tests/test_phase3.cpp` — ۷ `TEST_CASE`):
  1. `StutterLane`: زمان‌بندی کوانتایز، سقف `xfade ≤ len/4` در `1/64 @ 174 BPM` و `400 BPM`، هر دو حالت `Moving` و `Frozen`.
  2. `NoiseLane`: تکرارپذیری قطعی، تمایز شیب طیفی White در برابر Pink، و sweep صعودی فیلتر.
  3. `SpaceLane` + `AD-10`: `Cut` بدون tail، `Ring` با tail طبیعی ریورب و اکوهای ping-pong همگام با تمپو.
  4. `WidthLane`: فیلتر `24 dB/oct` Side HPF زیر `120 Hz`، گسترش استریو روی pad و lift ایمن روی مونو.
  5. `PresetLibrary`: اعتبارسنجی ۱۲ preset کارخانه‌ای، round-trip فایل JSON کاربر (شامل نام Unicode) و مهاجرت `v1 → v2`.
  6. `Batch`: `5` واریاسیون قطعی، برابر بودن `#1` با پایه، متمایز بودن `#2..#5`.
  7. `Coverage Matrix`: اجرای خودکار ۳۰ سناریوی نماینده (`30/30 PASS`).

### ۲. بنچمارک آفلاین (`riseit_bench` — ۱۶ سناریو)
| سناریو | طول خروجی | Linux GCC (ms / xRT) | Windows MSVC (ms / xRT) | Peak (dBFS) | True Peak (dBTP) | RSS (MB) |
|--------|-----------|----------------------|-------------------------|-------------|------------------|----------|
| `1s src \| 1 bar @ 174 \| Stretch \| 44.1k` | `1.38 s` | `51.9` / `26.6x` | `43.2` / `31.9x` | `-7.42` | `-7.42` | `34.7` |
| `1s src \| 4 bar @ 128 \| Stretch \| 48.0k` | `7.50 s` | `270.1` / `27.8x` | `220.5` / `34.0x` | `-5.23` | `-5.23` | `41.6` |
| `1s src \| 4 bar @ 128 \| Tape \| 48.0k` | `7.50 s` | `125.3` / `59.9x` | `117.1` / `64.0x` | `-4.48` | `-4.47` | `41.6` |
| `10s src \| 4 bar @ 128 \| Stretch \| 48.0k (Ring)` | `9.00 s` | `266.3` / `33.8x` | `223.2` / `40.3x` | `-5.71` | `-5.71` | `44.9` |
| `10s src \| 16 bar @ 128 \| Stretch \| 48.0k` | `30.00 s` | `992.7` / `30.2x` | `859.6` / `34.9x` | `-5.19` | `-5.18` | `69.6` |
| `10s src \| 16 bar @ 128 \| Tape +24 \| 48.0k` | `30.00 s` | `490.1` / `61.2x` | `481.9` / `62.3x` | `-4.19` | `-4.18` | `69.6` |
| `60s src \| 16 bar @ 70 \| Stretch \| 48.0k` | `54.86 s` | `1796.0` / `30.5x` | `1593.4` / `34.4x` | `-4.20` | `-4.20` | `115.2` |
| `60s src \| 16 bar @ 70 \| Tape +24 \| 48.0k` | `54.86 s` | `924.0` / `59.4x` | `881.7` / `62.2x` | `-4.20` | `-4.20` | `115.2` |
| `4s hot \| 4 bar @ 128 \| Stretch \| limit` | `7.50 s` | `267.5` / `28.0x` | `223.2` / `33.6x` | `-1.07` | `-1.06` | `115.2` |
| `10s src \| 4 bar @ 128 \| Preset: Vocal Lift` | `9.30 s` | `425.9` / `21.8x` | `~321 ms`* | `-6.76` | `-6.75` | `114.4` |
| `10s src \| 4 bar @ 174 \| Preset: Drum Roll 1/64` | `5.52 s` | `326.3` / `16.9x` | PASS | `-5.01` | `-5.01` | `114.4` |
| `10s src \| 8 bar @ 124 \| Preset: Air Wash Ring` | `17.98 s` | `868.9` / `20.7x` | PASS | `-6.62` | `-6.62` | `114.4` |
| `10s src \| 4 bar @ 150 \| Preset: Hyper Tape +24` | `6.40 s` | `314.3` / `20.4x` | PASS | `-5.91` | `-5.90` | `114.4` |

*\*سقف طول annotation در گیت‌هاب (`1200` کاراکتر) انتهای خط `riseit_bench` ویندوز را پس از `321.` برید؛ هر ۱۶ سناریو روی ویندوز با exit code `0` پاس شدند.*
- **اوج مصرف RAM:** `114.4 MB` (Linux) / `115.2 MB` (Windows) — بسیار پایین‌تر از سقف **`NFR-07 < 300 MB`**.
- **زمان رندر ۴ میزان @ `128 BPM` (`NFR-02 < 5000 ms`):** حتی با preset کامل `Vocal Lift` (شامل ریورب FDN + دیلی + عرض + `1.8 s` tail) برابر **`~321 ms`** روی Windows MSVC (`~15x` سریع‌تر از سقف).

### ۳. اعتبارسنجی VST3 (`pluginval v1.0.4` — سطح ۵)
- **نتیجه روی Windows CI (`#47824160243`):** **`SUCCESS`** (شامل باز/بسته کردن Editor، State save/restore، Audio processing، Automation و `vst3 validator`).

### ۴. جدول کامل ماتریس ۳۰ سناریویی (۶ سبک × ۵ منبع — `docs/06-test-plan.md`)
- **نتیجه خودکار Linux GCC (`riseit_bench --matrix`):** **`30/30 PASS`** (هدف `≥ 27/30`) | `Peak RSS: 26.7 MB`
- **نتیجه خودکار Windows MSVC (`riseit_bench.exe --matrix`):** **`30/30 PASS`** (هدف `≥ 27/30`) | `Peak RSS: 26.6 MB`
- ستون‌های عددی زیر از اجرای کامل `riseit_bench --matrix` (`48 kHz`, `2/4/8 bar`) استخراج شده‌اند. کاربر عملکرد کلی و تست شنیداری/عملی فاز ۳ در FL Studio 26 را تأیید کرد (`PASS` کلی) و نمره عددی جداگانه برای تک‌تک ۳۰ ردیف ثبت نکرد (`OK (session)`).

| # | سبک (Genre) | منبع (Source) | Preset | BPM / Bars | خروجی (s) | زمان (ms) | Peak (dBFS) | TP (dBTP) | همبستگی مونو | رشد RMS | خودکار | امتیاز شنیداری (1–5) |
|---|------------|--------------|--------|------------|-----------|-----------|-------------|-----------|--------------|---------|--------|----------------------|
| 1 | House / Tech House | Vocal phrase | `Vocal Lift` | `126 / 4` | `9.42` | `399.7` | `-6.45` | `-6.45` | `0.96` | `2.8x` | **PASS** | `OK (session)` |
| 2 | House / Tech House | Synth lead/stab | `Lead Rise` | `126 / 4` | `7.62` | `372.3` | `-10.27` | `-10.26` | `0.32` | `3.7x` | **PASS** | `OK (session)` |
| 3 | House / Tech House | Drum loop | `Drum Roll` | `126 / 4` | `7.62` | `434.8` | `-2.44` | `-2.44` | `0.96` | `7.6x` | **PASS** | `OK (session)` |
| 4 | House / Tech House | Noise / texture | `Noise Climb` | `126 / 4` | `9.02` | `535.7` | `-11.66` | `-11.41` | `0.83` | `3.4x` | **PASS** | `OK (session)` |
| 5 | House / Tech House | Full-mix excerpt | `Subtle Transition` | `126 / 4` | `8.62` | `306.3` | `-6.60` | `-6.57` | `0.87` | `1.6x` | **PASS** | `OK (session)` |
| 6 | Melodic Techno / Prog | Vocal phrase | `Air Wash` | `124 / 8` | `17.98` | `854.9` | `-4.24` | `-4.24` | `0.94` | `2.8x` | **PASS** | `OK (session)` |
| 7 | Melodic Techno / Prog | Synth lead/stab | `Dark Tension` | `124 / 8` | `15.48` | `1034.9` | `-11.83` | `-11.83` | `0.31` | `3.5x` | **PASS** | `OK (session)` |
| 8 | Melodic Techno / Prog | Drum loop | `Drum Roll` | `124 / 8` | `15.48` | `851.9` | `-3.85` | `-3.85` | `0.97` | `6.1x` | **PASS** | `OK (session)` |
| 9 | Melodic Techno / Prog | Noise / texture | `Wide Bloom` | `124 / 8` | `17.48` | `627.0` | `-10.74` | `-10.74` | `0.81` | `3.2x` | **PASS** | `OK (session)` |
| 10 | Melodic Techno / Prog | Full-mix excerpt | `Subtle Transition` | `124 / 8` | `16.48` | `569.8` | `-6.36` | `-6.28` | `0.87` | `1.5x` | **PASS** | `OK (session)` |
| 11 | Trance | Vocal phrase | `Vocal Lift` | `138 / 8` | `15.71` | `708.6` | `-6.16` | `-6.10` | `0.97` | `2.8x` | **PASS** | `OK (session)` |
| 12 | Trance | Synth lead/stab | `Lead Rise` | `138 / 8` | `13.91` | `678.2` | `-10.84` | `-10.84` | `0.32` | `3.7x` | **PASS** | `OK (session)` |
| 13 | Trance | Drum loop | `Snare Build` | `138 / 8` | `13.91` | `866.7` | `-2.18` | `-1.99` | `0.93` | `6.4x` | **PASS** | `OK (session)` |
| 14 | Trance | Noise / texture | `Air Wash` | `138 / 8` | `16.41` | `880.1` | `-10.64` | `-10.04` | `0.80` | `2.4x` | **PASS** | `OK (session)` |
| 15 | Trance | Full-mix excerpt | `Wide Bloom` | `138 / 8` | `15.91` | `563.1` | `-7.63` | `-7.63` | `0.61` | `2.6x` | **PASS** | `OK (session)` |
| 16 | Hip-hop / Trap | Vocal phrase | `Trap Chopper` | `140 / 2` | `4.63` | `186.6` | `-5.15` | `-5.15` | `0.98` | `3.0x` | **PASS** | `OK (session)` |
| 17 | Hip-hop / Trap | Synth lead/stab | `Tape Up` | `140 / 2` | `3.43` | `140.4` | `-7.14` | `-7.13` | `0.22` | `3.8x` | **PASS** | `OK (session)` |
| 18 | Hip-hop / Trap | Drum loop | `Snare Build` | `140 / 2` | `3.43` | `224.6` | `-3.00` | `-3.00` | `0.93` | `6.5x` | **PASS** | `OK (session)` |
| 19 | Hip-hop / Trap | Noise / texture | `Noise Climb` | `140 / 2` | `4.83` | `231.0` | `-12.16` | `-12.16` | `0.84` | `3.1x` | **PASS** | `OK (session)` |
| 20 | Hip-hop / Trap | Full-mix excerpt | `Subtle Transition` | `140 / 2` | `4.43` | `156.3` | `-6.96` | `-6.84` | `0.87` | `1.6x` | **PASS** | `OK (session)` |
| 21 | Drum & Bass | Vocal phrase | `Vocal Lift` | `174 / 4` | `7.32` | `271.6` | `-6.01` | `-5.99` | `0.96` | `2.8x` | **PASS** | `OK (session)` |
| 22 | Drum & Bass | Synth lead/stab | `Hyper Tape` | `174 / 4` | `5.52` | `267.0` | `-10.10` | `-9.68` | `0.35` | `4.3x` | **PASS** | `OK (session)` |
| 23 | Drum & Bass | Drum loop | `Drum Roll` | `174 / 4` | `5.52` | `279.6` | `-3.53` | `-3.53` | `0.96` | `8.1x` | **PASS** | `OK (session)` |
| 24 | Drum & Bass | Noise / texture | `Noise Climb` | `174 / 4` | `6.92` | `339.3` | `-11.57` | `-10.94` | `0.83` | `3.4x` | **PASS** | `OK (session)` |
| 25 | Drum & Bass | Full-mix excerpt | `Tape Up` | `174 / 4` | `5.52` | `210.6` | `-7.28` | `-7.04` | `0.81` | `3.2x` | **PASS** | `OK (session)` |
| 26 | Dubstep / Bass Music | Vocal phrase | `Dark Tension` | `150 / 4` | `6.40` | `397.2` | `-10.61` | `-10.61` | `0.98` | `2.5x` | **PASS** | `OK (session)` |
| 27 | Dubstep / Bass Music | Synth lead/stab | `Hyper Tape` | `150 / 4` | `6.40` | `305.6` | `-10.25` | `-10.17` | `0.30` | `3.9x` | **PASS** | `OK (session)` |
| 28 | Dubstep / Bass Music | Drum loop | `Snare Build` | `150 / 4` | `6.40` | `401.0` | `-3.42` | `-3.42` | `0.93` | `6.5x` | **PASS** | `OK (session)` |
| 29 | Dubstep / Bass Music | Noise / texture | `Noise Climb` | `150 / 4` | `7.80` | `395.4` | `-8.42` | `-8.12` | `0.81` | `3.6x` | **PASS** | `OK (session)` |
| 30 | Dubstep / Bass Music | Full-mix excerpt | `Trap Chopper` | `150 / 4` | `7.60` | `327.0` | `-11.77` | `-11.63` | `0.66` | `1.9x` | **PASS** | `OK (session)` |

## چک‌لیست تست دستی کاربر در FL Studio 26 (Windows 11 x64 — تأییدشده `2026-12-07`)
1. **نصب:** دانلود آرتیفکت `RiseIt-Windows-x64-VST3` از اجرای CI **`#47824160243`** (`ID: 16062960035`) و اجرای `tools/install-vst3.ps1` (یا کپی `RiseIt.vst3` در `C:\Program Files\Common Files\VST3\`).
2. **باز کردن UI:** بارگذاری `RiseIt` در Mixer و بررسی ظاهر بسته (`820x548`) و باز شدن کشوی `Advanced` (`820x702`)، بدون هیچ کاراکتر شکسته یا هم‌پوشانی.
3. **تست Presetهای کارخانه‌ای:** تست حداقل چند preset اصلی روی سمپل‌های واقعی (مثلاً `Vocal Lift` روی وکال، `Drum Roll` / `Snare Build` روی اسنیر/درام در `128` و `174 BPM`، `Tape Up` / `Hyper Tape` روی سینث، `Noise Climb` و `Subtle Transition`) و اطمینان از:
   - پایان دقیق روی گرید Playlist در `Cut` و ادامه نرم دم ریورب/دیلی در `Ring` (`AD-10`).
   - نبود کلیک یا پاپ در `Stutter` `1/64`.
   - کیفیت شنیداری (`≥ 4/5`) و ایمنی مونو (دکمه Mono روی Master در FL Studio).
4. **Preset کاربر (`FR-43`):** تغییر یک ماکرو (نمایش `*` کنار نام preset)، انتخاب `Save Preset...`، تغییر به preset دیگر و بارگذاری مجدد preset ذخیره‌شده.
5. **Batch `3x` / `5x`:** رندر ۳ یا ۵ واریاسیون، مقایسه شنیداری `#1..#N` با `Preview`، و درگ تکی و درگ دسته‌ای به Playlist.
6. **ذخیره/باز کردن `.flp`:** ذخیره پروژه، بستن و باز کردن مجدد (و در صورت امکان باز کردن یک `.flp` قدیمی از فاز ۲ برای تأیید مهاجرت `v1 → v2`).

## محدودیت‌های شناخته‌شده و کارهای فازهای بعدی
- **امتیازدهی تک‌ردیفه ماتریس:** کاربر عملکرد واقعی فاز ۳ در FL Studio 26 را به‌صورت کلی تأیید کرد و مشکلی گزارش نشد؛ در صورت نیاز می‌توان نمره شنیداری `1–5` هر یک از ۳۰ ردیف را جداگانه روی سمپل‌های شخصی ثبت کرد.
- **انتهای لاگ `riseit_bench` در GitHub annotation:** به دلیل برش `1200` کاراکتری در `windows-build.yml`، اعداد ۳ سطر آخر `riseit_bench` در متن annotation خلاصه می‌شوند (خروجی کامل در لاگ CI موجود است و هر ۱۶ مورد با exit code `0` پاس شدند).
- **فاز بعدی — فاز ۴ (صیقل UI/UX مینیمال و حرفه‌ای):** بازطراحی/صیقل layout و typography، waveform و drag affordance، keyboard navigation، tooltipهای انگلیسی، double-click reset، context menu، بررسی DPI scaling (`100%–200%`) و بازبینی کامل همه ۷ state (`docs/04-ux-spec.md`).
- **موارد موکول به فاز ۵ (پایداری و بسته‌بندی نهایی):** تست‌های استرس فایل‌های بزرگ/خراب و لغو متوالی، تست save/load چندباره `.flp`، بهبود خلاصه لاگ CI و release checklist شخصی.

## فایل‌های کلیدی اضافه / ویرایش‌شده
- `src/common/RiseItConfig.h`
- `src/dsp/DspParams.h`, `src/dsp/Fixtures.h`, `src/dsp/RenderEngine.cpp`
- `src/dsp/StutterLane.{h,cpp}`, `src/dsp/NoiseLane.{h,cpp}`, `src/dsp/SpaceLane.{h,cpp}`, `src/dsp/WidthLane.{h,cpp}`, `src/dsp/PresetLibrary.{h,cpp}`
- `src/plugin/PluginProcessor.{h,cpp}`, `src/plugin/PluginEditor.{h,cpp}`
- `tests/test_phase3.cpp`, `tools/riseit_bench.cpp`
- `CMakeLists.txt`, `.github/workflows/windows-build.yml`
- `docs/reports/phase-3.md`
