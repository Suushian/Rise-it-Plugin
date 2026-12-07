# 02 — Technical Architecture

## تصمیم اصلی
پلاگین یک **VST3 بر پایه JUCE** است که موتور اصلی آن **offline renderer** دارد. Audio thread فقط pass-through کانال و پخش preview از بافر آماده را انجام می‌دهد و نتیجه نهایی در worker thread به WAV رندر می‌شود. این تصمیم کیفیت، سادگی و قابلیت drag-out را بالا می‌برد و فشار real-time را حذف می‌کند.

## پلتفرم هدف و مدل Build
- **سیستم اجرای هدف:** Windows x64 (`Windows 10/11`).
- **میزبان هدف:** **FL Studio 26**.
- **فرمت و نقش پلاگین:** VST3 — فرض اولیه **Effect با audio pass-through** (قابل نصب روی Mixer بدون قطع صدای کانال؛ در زمان پخش Preview، خروجی preview با حفاظت ایمن روی باس پخش می‌شود) (`AD-14`).
- **کامپایلر و Build رسمی:** `CMake + MSVC`، با `C++20` در صورت سازگاری dependencyها (در غیر این صورت `C++17` با ثبت دلیل).
- **محیط توسعه و CI (`AD-13`):** در محیط سندباکس لینوکس، کد C++ و تست‌های واحد خالص DSP توسعه و اجرا می‌شوند؛ build رسمی `.vst3` ویندوز و اجرای تست‌های MSVC از طریق **GitHub Actions (`windows-latest`)** یا سیستم محلی کاربر انجام می‌شود. *(توجه: در ریپوی `Private`، دقیقه‌های runner ویندوز در پلن رایگان GitHub Actions ضریب ۲× مصرف می‌کنند؛ بهتر است triggerهای CI هدفمند/دستی یا path-filtered باشند.)*

## ماژول‌ها
```text
RiseIt
├─ PluginProcessor        // VST3 wrapper, pass-through, atomic host tempo, state, preview transport
├─ PluginEditor           // UI (English), drag source, parameter bindings
├─ SourceManager          // import, decode (incl. float32 headroom), trim, waveform, binary embed
├─ RenderEngine           // offline job scheduler, immutable snapshots, cancel, progress
├─ DSP/
│  ├─ StretchPitch        // Stretch (Signalsmith spectral) / Tape (coupled speed+pitch)
│  ├─ Stutter             // quantized grid-locked retrigger
│  ├─ FilterLane          // HP/LP/resonance automation + macro mapping
│  ├─ NoiseLayer          // filtered white/pink noise
│  ├─ AmpLane             // dry fade-in, bar-line dry gate & Ring tail padding
│  ├─ SpaceLane           // reverb/delay sends
│  ├─ WidthLane           // M/S width + Side HPF (<120 Hz mono safety)
│  └─ Safety              // DC remove, micro-fades, true-peak ceiling (-1 dBTP), TPDF dither
├─ PresetManager          // factory/user presets
├─ SettingsManager        // global user prefs (default Export folder, UI scale fallback)
├─ ExportManager          // persistent WAV files, atomic write, collision-safe versioning
└─ DragDropBridge         // JUCE external file drag + Explorer reveal fallback
```

## جریان داده
```text
Explorer / Browse
   → SourceManager.decode() [internal float32 + peak/gainScale]
   → waveform + region selection
   → ParameterState immutable snapshot
   → RenderEngine.submit(job)
   → DSP graph offline render (worker thread)
   → Safety (DC remove, micro-fades, -1.0 dBTP limiter, dither)
   → ExportManager.writeAtomic(WAV, next free vNN)
   → UI Ready state (unlock Drag WAV + Preview Riser)
   → DragDropBridge.performExternalDragDropOfFiles()
   → FL Studio Playlist
```

## Thread model
- **Message thread:** UI، drag/drop، تغییر parameter، شروع/لغو job، خواندن `std::atomic`های tempo/transport.
- **Render worker:** پردازش آفلاین، file I/O، encode/decode، export atomic.
- **Audio thread:** فقط pass-through صوتی، خواندن `AudioPlayHead` (BPM و time signature ← ذخیره در `std::atomic`) و پخش preview از بافر آماده (lock-free / atomic swap pointer با رهاسازی حافظه خارج از audio thread). بدون allocation، I/O یا lock طولانی.
- ارتباط worker → UI با queue/message امن (`AsyncUpdater` یا FIFO + timer)؛ هیچ pointer خام UI در worker نگهداری نشود.
- هر job شناسه یکتا (`uint64_t jobId`) و snapshot immutable دارد؛ با تغییر هر پارامتر یا BPM، job قدیمی cancel می‌شود و وضعیت خروجی قبلی فوراً به `Stale` می‌رود.
- خروجی فقط وقتی به UI اعلام می‌شود که فایل نهایی با موفقیت و به‌صورت atomic روی دیسک commit شده و `jobId` همچنان معتبر باشد.

## فرمت State (باینری + متادیتای JSON versioned)
برای حذف سربار **۳۳٪ کدگذاری Base64** (که در منبع ۶۰ ثانیه‌ای فایل `.flp` و مصرف رم را به‌شدت بزرگ می‌کرد)، state به‌صورت یک **کانتینر باینری ساده** ذخیره می‌شود (`AD-05`):

```text
[4 bytes]  magic: "RSIT"
[uint32]   containerVersion: 1          (little-endian)
[uint32]   metadataJsonLength           (bytes)
[N bytes]  UTF-8 JSON metadata
[uint32]   embeddedAudioLength          (bytes, 0 if empty)
[M bytes]  raw compressed audio bytes   (FLAC 24-bit; fallback: WAV)
```

نمونه `metadataJson` (`schemaVersion: 1`):
```json
{
  "schemaVersion": 1,
  "pluginVersion": "0.1.0",
  "presetName": "Vocal Lift",
  "bpm": 128.0,
  "syncToHostBpm": true,
  "timeSignature": { "numerator": 4, "denominator": 4 },
  "bars": 4,
  "mode": "stretch",
  "endBehavior": "cut",
  "tailSec": 1.5,
  "seed": 1,
  "batchCount": 1,
  "params": {
    "intensity": 0.7,
    "pitch": 12.0,
    "stutter": 0.0,
    "filter": 0.5,
    "space": 0.4,
    "width": 0.6,
    "level": 0.85,
    "noiseEnabled": false,
    "noiseAmount": 0.15,
    "advanced": {
      "curve": "exponential",
      "curveBend": 0.0,
      "noiseType": "pink",
      "hpStartHz": 80.0,
      "hpEndHz": 800.0,
      "lpStartHz": 1200.0,
      "lpEndHz": 18000.0,
      "resonance": 0.2,
      "reverbDelayMix": 0.6,
      "lowMonoHz": 120.0,
      "lowMonoEnabled": true,
      "stutterSource": "moving"
    }
  },
  "region": { "startSec": 0.0, "endSec": 1.2 },
  "source": {
    "filename": "vox_hook.wav",
    "encoding": "flac",
    "sampleRate": 48000,
    "channels": 2,
    "originalBitDepth": 32,
    "numSamples": 57600,
    "gainScale": 1.0
  },
  "export": { "sampleRate": 48000, "bitDepth": 24 }
}
```
- **حفظ headroom فایل‌های `32-bit float`:** چون FLAC فقط integer PCM تا 24-bit نگه می‌دارد، اگر `maxPeak > 1.0` باشد پیش از encode سیگنال با `1.0 / gainScale` مقیاس می‌شود و `gainScale` در متادیتا ثبت می‌گردد تا هنگام load دقیقاً بازیابی شود.
- اگر encode به FLAC در عمل مشکل داشت، fallback: WAV فشرده‌نشده با هشدار اندازه.
- render cache خارج از state است و در صورت نیاز بازتولید می‌شود.
- **تنظیمات سراسری خارج از state پروژه:** مسیر پوشه Export در `%APPDATA%/RiseIt/settings.json` نگهداری می‌شود تا جابه‌جایی پروژه بین مسیرها/سیستم‌ها دچار خطا نشود.

## مدیریت فایل خروجی
- مسیر پیش‌فرض: پوشه‌ای پایدار مثل `Documents/RiseIt/Exports` (قابل تغییر در Settings).
- فایل‌ها هرگز خودکار پاک یا **overwrite** نمی‌شوند؛ چون FL Studio ممکن است به فایل قبلی reference داده یا ویندوز آن را قفل کرده باشد. در هر رندر، نخستین شماره نسخه آزاد (`v01`, `v02`, ...) انتخاب می‌شود.
- نوشتن atomic: ابتدا فایل موقت در همان پوشه (`.tmp.<uuid>`), سپس `flush` و `rename` به نام نهایی.
- نام پیشنهادی:
```text
RiseIt_4bar_128bpm_Stretch_v01_seed001.wav
```
- در **Batch Variation** (۳ یا ۵ واریاسیون — قطعی در v1؛ `AD-17`)، هر فایل شماره/seed یکتا دارد و در صورت پشتیبانی FL Studio 26، همه با یک drag operation منتقل می‌شوند.

## Drag-and-drop
- ورودی: `FileDragAndDropTarget` برای drop از Windows Explorer.
- خروجی: `DragAndDropContainer::performExternalDragDropOfFiles()` روی فایل(های) WAV.
- drag **فقط** در وضعیت `Ready` و هنگام وجود فایل معتبر فعال است (در وضعیت `Stale` غیرفعال؛ `AD-12`).
- در فاز ۰ یک spike جداگانه روی ویندوز و **FL Studio 26** کاربر انجام می‌شود: درگ **یک WAV ثابت** و همچنین **درگ هم‌زمان چند WAV (batch drag)** به Playlist (`AD-17`).
- اگر FL Studio 26 drop تکی یا چندتایی را نپذیرد، تصمیم فاز ۰ یکی از این‌هاست:
  1. اصلاح فرمت/مسیر/نام فایل و تست مجدد؛
  2. fallback رسمی: `Export` + `Reveal in Explorer` (و برای batch، انتخاب/درگ تکی از لیست واریاسیون‌ها)؛
  3. بررسی مسیر جایگزین فقط در صورتی که بدون hack ناپایدار ممکن باشد.

## Dependencyها
- **JUCE**: فریم‌ورک پلاگین، UI، audio formats، DSP پایه، drag/drop. نسخه در فاز ۰ pin می‌شود.
- **Signalsmith Stretch**: موتور اولیه pitch/time از نوع **spectral / phase-vocoder** با لایسنس MIT. جبران latency/pre-roll و کیفیت روی stretch شدید در فاز ۱ benchmark می‌شود (`AD-06`).
- **Catch2 یا doctest**: تست واحد؛ انتخاب نهایی در فاز ۰.
- **pluginval**: تست سازگاری پلاگین در فاز ۵.
- از dependencyهای غیرضروری، شبکه‌ای یا AI runtime پرهیز می‌شود.

## ساختار ریپو
```text
/
├─ .github/workflows/     // CI build (windows-latest MSVC + unit tests)
├─ CMakeLists.txt
├─ README.md              // (استفاده Private/شخصی؛ بدون لایسنس انتشار عمومی)
├─ docs/
│  └─ reports/            // phase-0.md .. phase-5.md
├─ src/
│  ├─ plugin/
│  ├─ dsp/
│  ├─ ui/
│  └─ common/
├─ tests/
├─ presets/
├─ tools/
└─ third_party/ یا FetchContent/submoduleهای pinned
```

## ریسک‌های معماری
| ریسک | پاسخ |
|---|---|
| drag-out در FL نسخه هدف کار نکند | spike فاز ۰ روی ویندوز کاربر + fallback رسمی `Reveal in Explorer` |
| stretch شدید artifact بدهد | دو حالت `Stretch` / `Tape`، تست شنیداری، محدودیت range |
| کمبود طول منبع در حالت Tape (`+24 st` = سرعت 4×) | محاسبه طول پیش‌بافر با انتگرال منحنی سرعت + loop crossfade |
| state پروژه `.flp` بزرگ شود | کانتینر باینری FLAC بدون Base64، سقف 60s، cache خارج از state |
| قفل بودن فایل WAV در ویندوز/FL | عدم overwrite، نسخه‌گذاری افزایشی `vNN`، نوشتن atomic |
| UI هنگام رندر کند شود | worker thread + progress + cancel + immutable snapshot |
| ریپو هنوز Public است و لایسنس JUCE Private انتخاب شده | تغییر ریپو به `Private` در GitHub پیش از commit کد JUCE (`AD-09`) |
| تفاوت محیط توسعه لینوکس و هدف ویندوز | ساخت رسمی `.vst3` در GitHub Actions (`windows-latest` + MSVC) با trigger هدفمند |
