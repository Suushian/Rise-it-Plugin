# 04 — UX / Visual Specification

## اصل طراحی
یک صفحه‌ی مینیمال، تیره، حرفه‌ای و بدون شلوغی. کاربر باید در نگاه اول بفهمد:
1. سمپل کجاست؟
2. چقدر طول می‌کشد؟
3. چقدر شدید است؟
4. خروجی آماده است یا نه؟
5. چطور آن را به FL منتقل کند؟

> **زبان رابط کاربری (`AD-11`):** تمام برچسب‌ها، tooltipها، پیام‌های وضعیت و خطاهای **داخل پلاگین** باید **انگلیسی یکدست** باشند (رندر متن پیش‌فرض JUCE پشتیبانی پایداری از RTL و اتصال حروف فارسی ندارد). مستندات پروژه فارسی می‌ماند.

## ساختار صفحه
```text
┌────────────────────────────────────────────────────────────┐
│ RiseIt                      Preset ▾   BPM 128 [Sync]  ⚙  │
├────────────────────────────────────────────────────────────┤
│ [ Drop sample / Browse ]                                   │
│ Waveform + region start/end markers                        │
│ ────────────────────────────────────────────────────────── │
│ Bars: 1 2 [4] 8 16        Mode: Stretch / Tape             │
├────────────────────────────────────────────────────────────┤
│ Intensity ████████████ 70%                                 │
│ Pitch   Stutter   Filter   Space   Width   Level           │
├────────────────────────────────────────────────────────────┤
│ Advanced ▾   End: Cut / Ring   Noise: Off                  │
│ [Preview] [Render]          [ Drag WAV to Playlist ]  [📁] │
│ Status: Ready · 4 bars · 48kHz/24-bit · 00:07.50           │
└────────────────────────────────────────────────────────────┘
```
*(آیکون `⚙` تنظیمات سراسری Export/Sample Rate را باز می‌کند؛ آیکون `[📁]` اکشن fallback `Reveal in Explorer` است.)*

## کنترل‌های اصلی
برای جلوگیری از شلوغی، کنترل‌های سطح اول به سه گروه روشن محدود می‌شوند:
1. **ماکروهای صدا (۷ کنترل، سقف ۸):**
   - `Intensity` (اسکیل هم‌زمان endpoint laneها)
   - `Pitch` (`-24` تا `+24 st`)
   - `Stutter` (شدت/نرخ grid acceleration)
   - `Filter` *(تک‌ماکروی sweep depth/amount نسبت به منحنی HP/LP preset)*
   - `Space` (میزان reverb/delay افزایشی)
   - `Width` (mono تا wide)
   - `Level` (سطح خروجی)
2. **سوئیچ‌های compact ساختار (۴ مورد):**
   - `Bars` (`1 / 2 / 4 / 8 / 16`)
   - `Mode` (`Stretch / Tape`)
   - `End` (`Cut / Ring`)
   - `Noise` (`Off / On`)
3. **اکشن‌های workflow:**
   - `Preview`، `Render`، `Drag WAV to Playlist` (+ `Reveal in Explorer`)

**Advanced drawer** فقط در صورت باز شدن نمایش داده می‌شود:
- `curve shape` (`Linear / Exponential / S-Curve`) و `bend`
- `start / end amounts` هر lane
- جزئیات فیلتر: `HP start/end`، `LP start/end`، `Resonance`
- `Noise amount` و نوع (`White / Pink`)
- `Reverb / Delay balance` و `Tail length` (`0.5–4.0 s` در حالت Ring)
- `Stutter source` (`Moving / Frozen`)
- `Low-end Mono Safety` (`On/Off`, `120 Hz`)
- `Batch count` (`1 / 3 / 5` — قطعی در v1؛ `AD-17`) و `Seed` + امکان انتخاب واریاسیون فعال برای Preview/Drag تکی در صورت نیاز

> **رفتار Drag در حالت Batch (`count > 1`):** برچسب دکمه به تعداد فایل‌ها به‌روز می‌شود (مثلاً `Drag 3 WAVs to Playlist`). اگر FL Studio 26 درگ چندتایی را نپذیرد، کاربر می‌تواند از selector کوچک واریاسیون (`#1..#N`) هر فایل را جداگانه Preview/Drag کند یا پوشه را با `[📁]` باز نماید.

## رفتار دکمه Preview (`FR-23`)
- در حالت `Empty` یا `Rendering`: غیرفعال.
- در حالت `Loaded` (پیش از رندر) یا `Stale`: پخش **region انتخاب‌شده از منبع خام** (برچسب/tooltip: `Preview Source`).
- در حالت `Ready`: پخش **خروجی رندرشده** (`Preview Riser`) با امکان سوییچ سریع به منبع خام (مثلاً `Shift+Click` یا toggle کوچک `Src / Out`).

## Stateهای رابط
| State | رفتار |
|---|---|
| **Empty** | drop zone فعال، `Preview` / `Render` / `Drag` غیرفعال، پیام راهنمای کوتاه |
| **Loaded** | waveform، region markers، controls، `Preview Source` و `Render` فعال؛ `Drag` غیرفعال |
| **Rendering** | progress bar، دکمه `Cancel` فعال؛ `Drag` و `Preview` غیرفعال |
| **Ready** | `Drag WAV to Playlist` فعال، `Reveal in Explorer` فعال، `Preview Riser` فعال |
| **Stale** | badge واضح `Re-render required`، **`Drag` غیرفعال** (`AD-12`)، `Render` برجسته |
| **Error** | پیام دقیق و قابل بازیابی، دکمه retry/browse، بدون crash، `Drag` غیرفعال |
| **Dragging** | نشانگر بصری واضح روی دکمه Drag، فایل معتبر قفل‌نشده |

## زبان بصری
- پس‌زمینه: زغالی/گرافیتی، نه مشکی خالص.
- Accent: یک رنگ اصلی (مثلاً amber یا cyan)؛ فقط برای action اصلی و state آماده (`Ready`).
- فونت: خوانا، ترجیحاً Inter یا فونت سیستمی sans-serif ویندوز (مثل Segoe UI).
- گوشه‌ها: کمی گرد، بدون کارت‌های تو در توی اضافه.
- waveform: تک‌رنگ یا دوکاناله با opacity پایین و هایلایت روشن‌تر برای region انتخابی.
- animation: فقط transitionهای کوتاه و کاربردی؛ بدون حرکت تزئینی مداوم.

## دسترسی‌پذیری
- کنتراست متن اصلی حداقل مطابق **WCAG AA**.
- همه کنترل‌ها با کیبورد قابل focus و تغییر باشند.
- tooltip انگلیسی کوتاه برای کنترل‌های غیربدیهی.
- نمایش مقدار عددی کنار sliderها.
- double-click برای reset به مقدار پیش‌فرض.
- راست‌کلیک (context menu) برای `Reset` یا `Copy value`.
- scaleپذیری UI در `100% / 125% / 150% / 200%` بدون break شدن layout.

## متن‌های محصول (نمونه انگلیسی داخل UI)
کوتاه، مستقیم و بدون اصطلاحات اضافه:
- Empty: `Drop a WAV/AIFF sample here, or click Browse.` *(یک سمپل بیندازید یا Browse را بزنید.)*
- Error (export): `Could not write output file. Check your Export folder path.` *(فایل خروجی نوشته نشد. مسیر پوشه Export را بررسی کنید.)*
- Stale (BPM): `BPM changed. Click Render to update output.` *(تمپو تغییر کرده است. برای خروجی جدید Render بزنید.)*
- Stale (params): `Parameters changed. Re-render required.` *(تنظیمات تغییر کرده است. رندر مجدد لازم است.)*
- Ready / Drag: `WAV ready. Drag it to the Playlist.` *(فایل WAV آماده است. به Playlist بکشید.)*

## معیار پذیرش UX
- کاربر جدید بدون راهنما بتواند در کمتر از ۳۰ ثانیه اولین خروجی را بگیرد.
- هیچ modal غیرضروری در workflow اصلی وجود نداشته باشد.
- دکمه `Drag WAV to Playlist` **فقط** در وضعیت `Ready` (وقتی فایل واقعی، معتبر و مطابق تنظیمات فعلی است) فعال باشد.
- تمام متن‌های داخل پلاگین انگلیسی یکدست و بدون کاراکتر شکسته باشند.
- خطاها قابل فهم و قابل بازیابی باشند.
