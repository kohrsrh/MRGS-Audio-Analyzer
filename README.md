# MRGS Audio Analyzer

Arduino sketches for acoustic science research on the **Domino4 CWA v2+** (ESP32-S3) platform, developed for student science fair projects at MRGS.

The device records audio via a MEMS microphone, performs FFT (Fast Fourier Transform) spectral analysis, displays results on an OLED screen, and logs data to a CSV file on a microSD card — **no computer needed during data collection**.

---

## Current Experiments

| Sketch | Description | Data File |
|--------|-------------|-----------|
| [`clarinet_reed_analysis`](sketches/clarinet_reed_analysis/) | Compares harmonic spectrum of four clarinet reed materials (Cane, PLA, Resin, Carbon Fibre) | `REED.CSV` |
| [`guitar_analysis`](sketches/guitar_analysis/) | Measures harmonic spectrum and sustain decay of guitar strings | `GUITAR.CSV` |

> **Coming soon:** Guitar string material comparison (nylon vs steel vs various wound strings)

---

## Hardware

### Required for all experiments

| Component | Description | Notes |
|-----------|-------------|-------|
| **Domino4 CWA v2+** | Core — ESP32-S3(FN8), 8MB flash | The brain of the device |
| **ISA xChip** | Sound sensor — TDK ICS-43434 MEMS I²S microphone | Plugs onto CWA |
| **PLA xChip** | Battery | Powers the CWA portably |
| **microSD card** | 32GB or smaller, **formatted FAT32** | Holds the CSV data files |

> ⚠️ **SD card format:** The card **must** be FAT32. exFAT (common on cards > 32GB) will not work. Use an 8GB card to be safe. Format instructions: [Windows](https://support.microsoft.com/en-us/topic/how-to-format-a-hard-disk-in-windows-xp-30b1f985-5a4d-0a4d-01cd-b06ba82e0e7c) | [Mac](https://support.apple.com/guide/disk-utility/format-a-disk-for-windows-computers-dskutl1010/mac)

### Pin Assignments (CWA v2+)

```
ISA xChip (I2S microphone)
  WS  (Word Select)  → GPIO 43
  SCK (Bit Clock)    → GPIO 44
  SD  (Data)         → GPIO 1
  Channel: RIGHT

ODA xChip (OLED display) — clarinet sketch only
  SDA → GPIO 17
  SCL → GPIO 18
  I²C address: 0x3C

SD Card (CWA v2+ expansion port)
  SCK  → GPIO 36
  MISO → GPIO 38
  MOSI → GPIO 37
  CS   → GPIO 35

LED
  Red LED → GPIO 40  (HIGH = on)
```

> ℹ️ The ISA uses the serial port pins (GPIO 43 & 44). This means the ISA **can stay attached** during programming via USB-C — unlike older programmers. No need to disconnect it for uploads.

> ⚠️ **GPIO 0** is permanently LOW on the CWA v2+ and cannot be used as a button input.

---

## Software Setup

### 1. Install Arduino IDE

Download from [arduino.cc](https://www.arduino.cc/en/software) — use version 2.x.

### 2. Install ESP32 Board Package

1. Open Arduino IDE → **File → Preferences**
2. In "Additional boards manager URLs", paste:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
3. Go to **Tools → Board → Boards Manager**
4. Search for `esp32` and install **"esp32 by Espressif Systems"** (version 2.x or 3.x)

### 3. Install Required Libraries

Go to **Tools → Manage Libraries** and install:

| Library | Author | Used by |
|---------|--------|---------|
| `arduinoFFT` | Enrique Conde Gomez | Both sketches |
| `SSD1306Ascii` | Bill Greiman | Clarinet sketch only |

The `SD` library comes built into the ESP32 board package — no separate install needed.

### 4. Configure Arduino IDE Settings

Before uploading any sketch, set these in the **Tools** menu:

| Setting | Value |
|---------|-------|
| Board | **ESP32S3 Dev Module** |
| Flash Size | **8MB** |
| Partition Scheme | **Default 8MB with spiffs** |
| USB CDC on Boot | **Enabled** ← required for Serial Monitor |
| Port | CWA USB-C port |

---

## Uploading a Sketch

> **Important:** Uploading an Arduino sketch replaces any MaxIQ UF2 app currently on the CWA. To restore a UF2 app later, see [Restoring a UF2 App](#restoring-a-uf2-app) below.

1. Connect the CWA to your computer via USB-C
2. Open the sketch folder (e.g. `sketches/clarinet_reed_analysis/`)
3. Open `clarinet_reed_analysis.ino` in Arduino IDE
4. Confirm all Tools settings listed above
5. Click **Upload** (→ arrow button)
6. The IDE will compile and flash — this takes about 30–60 seconds
7. When done, open **Tools → Serial Monitor** at **115200 baud** to confirm it's running

---

## Using the Clarinet Reed Analysis Sketch

### What it measures

For each sustained note played:
- Fundamental frequency (Hz) and musical note name
- Cents deviation from equal temperament
- Peak loudness (dBFS)
- Odd/Even harmonic energy ratio (the clarinet's acoustic fingerprint)
- Brightness Index (proportion of energy in upper harmonics H4–H9)
- H2 through H9 harmonic percentages

### Step-by-step operation

**No button, no computer needed — the device is fully standalone.**

#### Step 1 — Power on
The OLED shows a splash screen, then a status screen confirming the SD card is found (or not). If it says `SD card: NOT FOUND`, check that the card is inserted and formatted FAT32.

#### Step 2 — Select your reed material
The display cycles through the four reed types, showing each for 2 seconds:
```
Cane → PLA → Res → CF → Cane → ...
```
When your reed material appears on screen, **tap the microphone, knock on the table, or say "hey"** to lock in that selection. The display confirms your choice.

#### Step 3 — Record a trial
The display shows `Play a note to start recording`. Play a sustained note on the clarinet. The **red LED lights up** when the trigger threshold is met and recording begins. Hold the note steady for 2–3 seconds. Results appear on the OLED automatically.

#### Step 4 — Repeat trials
The display returns to the ready screen. Play another note for another trial on the same reed. The sample number increments automatically.

#### Step 5 — Change reed material
Press the **↻ (reset) button** on the CWA. The selection cycle starts again from `Cane`.

### Adjusting the trigger threshold

If background noise causes false triggers, increase `TRIGGER_DBFS` (e.g. from `-30` to `-25`).  
If the instrument struggles to trigger recording, decrease it (e.g. from `-30` to `-35`).

```cpp
// In clarinet_reed_analysis.ino — near the top of the file:
#define TRIGGER_DBFS   -30.0    // change this value
```

### Reading the data

The SD card will contain a file called `REED.CSV`. Open it in Excel or Google Sheets. See [`docs/REED_CSV_Data_Dictionary.md`](docs/REED_CSV_Data_Dictionary.md) for a full explanation of every column.

---

## Using the Guitar Analysis Sketch

### What it measures

For each plucked string:
- Fundamental frequency (Hz) and note name
- Harmonics H2–H5 (frequency and % of fundamental)
- Peak loudness (dBFS)
- Sustain duration (ms) — how long the note rings before decaying

### Step-by-step operation

1. Insert formatted SD card and power on — red LED blinks 3 times = ready
2. Pluck a guitar string
3. The sketch auto-detects the pluck; LED goes solid during analysis
4. Results print to Serial Monitor and save to `GUITAR.CSV`
5. LED turns off when done — wait 2 seconds, then pluck again

### Adjusting the trigger threshold

```cpp
// In guitar_analysis.ino:
#define TRIGGER_THRESHOLD  500000   // increase to reduce false triggers
                                     // decrease if plucks aren't detected
```

---

## Data Files

Both sketches are designed to **resume from where they left off** if the device is powered off and on again. The sample number counter reads the existing CSV on boot and continues numbering from the last row.

| File | Created by | Contents |
|------|-----------|----------|
| `REED.CSV` | Clarinet sketch | One row per recording trial |
| `GUITAR.CSV` | Guitar sketch | One row per pluck |

Full column documentation: [`docs/REED_CSV_Data_Dictionary.md`](docs/REED_CSV_Data_Dictionary.md)

---

## Troubleshooting

### SD card not found

1. Confirm the card is fully seated in the expansion port
2. Confirm it is formatted **FAT32** (not exFAT or NTFS)
3. Try a different card — some brands are fussy at the 4MHz SPI clock used here
4. Open Serial Monitor (115200 baud) — the sketch will report the specific failure

### Sketch crashes / restarts in a loop (Guru Meditation Error)

- Make sure you are using the correct board settings (ESP32S3 Dev Module, 8MB flash)
- The `Stack canary watchpoint triggered` error means a function allocated too much memory on the stack — this is fixed in the current versions of both sketches by keeping large audio/FFT arrays as global variables

### Device doesn't appear as a port in Arduino IDE

- Make sure **USB CDC on Boot** is set to **Enabled** in the Tools menu
- Try a different USB-C cable (some cables are charge-only)
- On Windows, you may need to install the [CP210x driver](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers)

### Selection cycle triggers too easily / won't stop cycling

Lower the select threshold to make it less sensitive:
```cpp
#define SELECT_DBFS   -40.0    // more negative = less sensitive
```

---

## Restoring a UF2 App

If you want to go back to a MaxIQ UF2 application after using Arduino:

1. Visit [apps.maxiq.space](https://apps.maxiq.space)
2. **Double-click** the ↻ (reset) button on the CWA — a drive called `CWA` appears on your computer
3. Drag and drop the desired `.uf2` file onto the CWA drive
4. The core reboots automatically and runs the new app

---

## Repository Structure

```
MRGS-Audio-Analyzer/
├── README.md                        ← you are here
├── sketches/
│   ├── clarinet_reed_analysis/
│   │   └── clarinet_reed_analysis.ino
│   └── guitar_analysis/
│       └── guitar_analysis.ino
├── docs/
│   ├── REED_CSV_Data_Dictionary.md  ← column-by-column data guide
│   └── harmonics_primer.md          ← what harmonics are and how FFT works
├── hardware/
│   └── pin_reference.md             ← all GPIO pin assignments
└── data-templates/
    ├── REED_template.csv            ← empty CSV with correct headers
    └── GUITAR_template.csv          ← empty CSV with correct headers
```

---

## Background: How the FFT Works

See [`docs/harmonics_primer.md`](docs/harmonics_primer.md) for a full explanation of:
- What sound waves and harmonics are
- Why the clarinet's physics suppresses even harmonics
- What Brightness Index and Odd/Even Ratio mean
- How the Fast Fourier Transform converts a waveform into a frequency spectrum
- What to look for when comparing materials

---

## Project Credits

Developed for MRGS student science fair research.  
Hardware: [MaxIQ / Domino4 CWA v2+](https://www.maxiq.space) — ESP32-S3 based modular science platform.
