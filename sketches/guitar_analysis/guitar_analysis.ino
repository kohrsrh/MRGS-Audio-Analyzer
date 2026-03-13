// =============================================================
//  GUITAR ANALYSIS SKETCH
//  Hardware: Domino4 CWA v2+ core (ESP32-S3) + ISA xChip
//            + PLA battery xChip + SD card on expansion port
//  Measures: Harmonic spectrum (FFT) + Sustain decay
//
//  FLASHING THIS SKETCH
//  ---------------------
//  This sketch is uploaded via Arduino IDE — it will REPLACE
//  whatever UF2 application is currently on the core. To restore
//  any MaxIQ UF2 application afterward:
//    1. Visit https://apps.maxiq.space/
//    2. Double-click the ↻ (reset) button on the CWA to enter
//       UF2 mode — a "CWA" drive appears on your computer
//    3. Drag-and-drop the desired .uf2 file onto the CWA drive
//    4. The core reboots and runs the UF2 app immediately
//  Note: The UF2 bootloader itself is restored the same way —
//  visit apps.maxiq.space and click "Install" if needed.
//
//  ARDUINO SETTINGS (Tools menu):
//    Board:            ESP32S3 Dev Module
//    Flash Size:       8MB
//    USB CDC on Boot:  Enabled      ← required for Serial Monitor
//    Port:             CWA USB-C port
//    Upload Speed:     (inconsequential over USB-C)
//
//  ISA PIN CONNECTIONS (CWA v2+):
//    WS  -> TX  (GPIO 43)
//    SCK -> RX  (GPIO 44)
//    SD  -> IO  (GPIO 1)
//    Channel: RIGHT
//
//  NOTE: Because ISA uses the serial port pins (43 & 44), the
//  ISA CAN stay attached when programming via USB-C — unlike
//  the older PPU programmer. No need to detach for uploads.
//  Serial Monitor also works fine over USB-C with ISA attached.
//
//  SD CARD CONNECTIONS (CWA v2+ expansion port):
//    SCK  -> GPIO 36
//    MISO -> GPIO 38
//    MOSI -> GPIO 37
//    CS   -> GPIO 35
//
//  REQUIRED LIBRARIES (install via Arduino Library Manager):
//    - arduinoFFT  (by Enrique Conde Gomez)
//    - SD          (built into Arduino/ESP32)
//
//  HOW TO USE:
//    1. Format microSD card as FAT32, insert into SD slot
//    2. Attach PLA battery xChip for portable use
//    3. Power on — red LED blinks 3 times = ready
//    4. Pluck a guitar string
//    5. Sketch auto-detects sound, LED solid during analysis
//    6. Results print to Serial Monitor AND save to GUITAR.CSV
//    7. Open GUITAR.CSV in Excel/Sheets to compare plucks
//
//  SERIAL MONITOR: 115200 baud
// =============================================================

#include <driver/i2s.h>
#include <arduinoFFT.h>
#include <SD.h>
#include <SPI.h>

// --- Pin Definitions (CWA v2+ / ESP32-S3) ---
#define I2S_WS    43   // Word Select  -> ISA WS
#define I2S_SCK   44   // Bit Clock    -> ISA SCK
#define I2S_SD    1    // Data In      -> ISA SD

// SD card — CWA v2+ expansion port
#define SD_SCK    36
#define SD_MISO   38
#define SD_MOSI   37
#define SD_CS     35

// CWA v2+ LEDs
#define LED_RED   40   // Top red LED  (HIGH = on)
// GPIO 39 = RGB Neopixel (not used here)

// --- Audio Settings ---
#define SAMPLE_RATE        44100
#define FFT_SAMPLES        2048    // Power of 2; gives ~21.5 Hz frequency resolution
#define SUSTAIN_DURATION   4000    // ms to monitor amplitude decay after pluck
#define TRIGGER_THRESHOLD  500000  // Raw amplitude to detect a pluck
                                   // Increase if false triggers; decrease if misses

// --- FFT ---
double vReal[FFT_SAMPLES];
double vImag[FFT_SAMPLES];
ArduinoFFT<double> FFT = ArduinoFFT<double>(vReal, vImag, FFT_SAMPLES, SAMPLE_RATE);

// --- SD Card ---
File logFile;
const char* LOG_FILE = "/GUITAR.CSV";   // 8.3 format for FAT32
int sampleNumber = 0;
bool sdAvailable = false;

// =============================================================
//  SETUP
// =============================================================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("========================================");
  Serial.println("  GUITAR ANALYSIS — Domino4 CWA v2+");
  Serial.println("========================================");

  pinMode(LED_RED, OUTPUT);
  digitalWrite(LED_RED, LOW);

  setupI2S();
  setupSD();

  Serial.println("Ready! Pluck a string to begin.");
  blinkReady();
}

// =============================================================
//  MAIN LOOP
// =============================================================
void loop() {
  if (waitForTrigger()) {
    digitalWrite(LED_RED, HIGH);
    Serial.println("--- Sound detected! Analyzing... ---");

    captureAndAnalyzeFFT();
    float sustainMs = measureSustain();

    Serial.print("Sustain: ");
    Serial.print(sustainMs, 1);
    Serial.println(" ms");
    Serial.println();

    sampleNumber++;
    digitalWrite(LED_RED, LOW);
    delay(2000);
    blinkReady();
    Serial.println("Ready — pluck again.");
  }
}

// =============================================================
//  I2S SETUP (ESP32-S3)
// =============================================================
void setupI2S() {
  i2s_config_t cfg = {
    .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate          = SAMPLE_RATE,
    .bits_per_sample      = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format       = I2S_CHANNEL_FMT_ONLY_RIGHT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count        = 4,
    .dma_buf_len          = 256,
    .use_apll             = false,
    .tx_desc_auto_clear   = false,
    .fixed_mclk           = 0
  };
  i2s_pin_config_t pins = {
    .bck_io_num     = I2S_SCK,
    .ws_io_num      = I2S_WS,
    .data_out_num   = I2S_PIN_NO_CHANGE,
    .data_in_num    = I2S_SD
  };
  i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pins);
  i2s_zero_dma_buffer(I2S_NUM_0);
  Serial.println("I2S mic initialized.");
}

// =============================================================
//  SD CARD SETUP
// =============================================================
void setupSD() {
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS)) {
    Serial.println("WARNING: No SD card detected. Serial output only.");
    sdAvailable = false;
    return;
  }
  sdAvailable = true;
  Serial.println("SD card ready.");

  if (!SD.exists(LOG_FILE)) {
    logFile = SD.open(LOG_FILE, FILE_WRITE);
    if (logFile) {
      logFile.println(
        "Sample#,Fundamental_Hz,Note,"
        "H2_Hz,H2_pct,H3_Hz,H3_pct,"
        "H4_Hz,H4_pct,H5_Hz,H5_pct,"
        "Peak_dBFS,Sustain_ms"
      );
      logFile.close();
      Serial.println("Created GUITAR.CSV");
    }
  } else {
    logFile = SD.open(LOG_FILE, FILE_READ);
    while (logFile.available()) {
      if (logFile.read() == '\n') sampleNumber++;
    }
    logFile.close();
    sampleNumber--;
    Serial.print("Resuming from sample #");
    Serial.println(sampleNumber);
  }
}

// =============================================================
//  WAIT FOR A PLUCK TRIGGER
// =============================================================
bool waitForTrigger() {
  int32_t buf[1];
  size_t bytesRead;
  while (true) {
    i2s_read(I2S_NUM_0, buf, sizeof(buf), &bytesRead, portMAX_DELAY);
    if (abs(buf[0] >> 8) > TRIGGER_THRESHOLD) return true;
  }
}

// =============================================================
//  FFT CAPTURE & ANALYSIS
// =============================================================
void captureAndAnalyzeFFT() {
  int32_t raw[FFT_SAMPLES];
  size_t bytesRead;
  i2s_read(I2S_NUM_0, raw, sizeof(raw), &bytesRead, portMAX_DELAY);

  double peakAmp = 0;
  for (int i = 0; i < FFT_SAMPLES; i++) {
    vReal[i] = (double)(raw[i] >> 8);
    vImag[i] = 0.0;
    if (abs(vReal[i]) > peakAmp) peakAmp = abs(vReal[i]);
  }

  FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();

  double freqRes = (double)SAMPLE_RATE / FFT_SAMPLES;
  int minBin = (int)(60.0 / freqRes);
  int maxBin = (int)(1200.0 / freqRes);

  double fundMag = 0;
  int fundBin = minBin;
  for (int i = minBin; i < maxBin; i++) {
    if (vReal[i] > fundMag) { fundMag = vReal[i]; fundBin = i; }
  }

  double fundHz = fundBin * freqRes;
  String note   = freqToNote(fundHz);
  double peakDB = 20.0 * log10(peakAmp / 8388607.0);

  Serial.println("--- FFT RESULTS ---");
  Serial.print("Fundamental: "); Serial.print(fundHz, 1);
  Serial.print(" Hz  Note: "); Serial.println(note);
  Serial.print("Peak level:  "); Serial.print(peakDB, 1); Serial.println(" dBFS");

  double hHz[4], hPct[4];
  Serial.println("Harmonics:");
  for (int h = 2; h <= 5; h++) {
    int targetBin   = (int)((fundHz * h) / freqRes);
    int searchRange = max(3, (int)(fundBin * 0.10));
    double maxMag = 0;
    int bestBin = targetBin;
    for (int b = targetBin - searchRange; b <= targetBin + searchRange; b++) {
      if (b > 0 && b < FFT_SAMPLES / 2 && vReal[b] > maxMag) {
        maxMag = vReal[b]; bestBin = b;
      }
    }
    hHz[h-2]  = bestBin * freqRes;
    hPct[h-2] = (maxMag / fundMag) * 100.0;
    Serial.print("  H"); Serial.print(h); Serial.print(": ");
    Serial.print(hHz[h-2], 1); Serial.print(" Hz (");
    Serial.print(hPct[h-2], 1); Serial.println("% of fundamental)");
  }

  if (sdAvailable) {
    logFile = SD.open(LOG_FILE, FILE_APPEND);
    if (logFile) {
      logFile.print(sampleNumber); logFile.print(",");
      logFile.print(fundHz, 2);   logFile.print(",");
      logFile.print(note);        logFile.print(",");
      for (int h = 0; h < 4; h++) {
        logFile.print(hHz[h], 2);  logFile.print(",");
        logFile.print(hPct[h], 2); logFile.print(",");
      }
      logFile.print(peakDB, 2); logFile.print(",");
      // Row completed by measureSustain()
      logFile.close();
    }
  }
}

// =============================================================
//  SUSTAIN DECAY MEASUREMENT
// =============================================================
float measureSustain() {
  int32_t buf[1];
  size_t bytesRead;
  unsigned long startTime    = millis();
  unsigned long lastLoudTime = startTime;
  long silenceThresh = TRIGGER_THRESHOLD / 10;

  while (millis() - startTime < SUSTAIN_DURATION) {
    i2s_read(I2S_NUM_0, buf, sizeof(buf), &bytesRead, portMAX_DELAY);
    if (abs(buf[0] >> 8) > silenceThresh) lastLoudTime = millis();
  }

  float sustainMs = (float)(lastLoudTime - startTime);

  if (sdAvailable) {
    logFile = SD.open(LOG_FILE, FILE_APPEND);
    if (logFile) {
      logFile.println(sustainMs, 1);
      logFile.close();
    }
  }
  return sustainMs;
}

// =============================================================
//  FREQUENCY -> MUSICAL NOTE  (e.g. 440 Hz -> A4)
// =============================================================
String freqToNote(double freq) {
  if (freq <= 0) return "?";
  const char* n[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
  int midi = (int)round(12.0 * log2(freq / 440.0) + 69);
  int oct  = (midi / 12) - 1;
  int idx  = midi % 12;
  if (idx < 0) idx += 12;
  return String(n[idx]) + String(oct);
}

// =============================================================
//  LED HELPERS (CWA v2+: HIGH = on)
// =============================================================
void blinkReady() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_RED, HIGH); delay(150);
    digitalWrite(LED_RED, LOW);  delay(150);
  }
}
