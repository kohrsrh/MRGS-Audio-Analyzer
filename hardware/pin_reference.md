# Hardware Pin Reference — Domino4 CWA v2+

All GPIO assignments for the MRGS Audio Analyzer sketches.

## ESP32-S3 Core (CWA v2+)

### ISA xChip — I²S Microphone (TDK ICS-43434)

| Signal | GPIO | Notes |
|--------|------|-------|
| WS (Word Select) | 43 | Also the TX serial pin — ISA can stay attached during USB-C programming |
| SCK (Bit Clock) | 44 | Also the RX serial pin |
| SD (Data In) | 1 | |
| Channel | RIGHT | Configured in `I2S_CHANNEL_FMT_ONLY_RIGHT` |

### ODA xChip — OLED Display (SSD1306, 128×64)

| Signal | GPIO | Notes |
|--------|------|-------|
| SDA | 17 | I²C data |
| SCL | 18 | I²C clock |
| I²C Address | 0x3C | |

### SD Card (CWA v2+ Expansion Port)

| Signal | GPIO | Notes |
|--------|------|-------|
| SCK | 36 | SPI clock |
| MISO | 38 | SPI data in |
| MOSI | 37 | SPI data out |
| CS | 35 | Chip select — pulled HIGH before SPI.begin() |

### Onboard LEDs

| LED | GPIO | Active |
|-----|------|--------|
| Red LED | 40 | HIGH |
| RGB Neopixel | 39 | Not used in current sketches |

---

## Known Hardware Quirks

### GPIO 0 — Do Not Use as Input
GPIO 0 is permanently pulled LOW on the CWA v2+ and cannot be used as a button or input trigger. It will always read LOW regardless of any external signal.

### SPI Clock Speed
The SD card is initialized at **4 MHz** (not the ESP32 default of 80 MHz). Some SD cards are unreliable at full speed during initialization on the CWA expansion port traces. 4 MHz is universally compatible and more than sufficient for CSV writes.

### CS Pin Pre-Pull
The SD CS pin (GPIO 35) is explicitly driven HIGH before `SPI.begin()` is called. Without this, some SD cards do not enter SPI mode correctly and fail to initialize.

### I2S and SPI Bus Sharing
The I2S microphone and SD card use separate buses (I2S and SPI respectively) so there is no bus conflict. However, the SD card is re-initialized before every write in the clarinet sketch to guard against bus state corruption after heavy FFT processing.

### Stack Memory
The ESP32-S3's default `loopTask` stack is **8 KB**. FFT and audio buffers must be declared as **global variables**, not local function variables. A 4096-sample `int32_t` audio buffer alone is 16 KB — declaring it locally will overflow the stack and cause a `Stack canary watchpoint triggered` crash.
