// =============================================================
//  CLARINET REED ANALYSIS SKETCH
//  Hardware: Domino4 CWA v2+ (ESP32-S3)
//            + ISA xChip  (sound sensor)
//            + ODA xChip  (0.96" OLED display)
//            + PLA xChip  (battery)
//            + SD card on expansion port
//
//  FLASHING THIS SKETCH
//  ---------------------
//  Upload via Arduino IDE over USB-C. To restore any MaxIQ
//  UF2 app: double-click ↻, drag .uf2 to CWA drive.
//  Restore UF2 bootloader at https://apps.maxiq.space
//
//  ARDUINO SETTINGS (Tools menu):
//    Board:            ESP32S3 Dev Module
//    Flash Size:       8MB
//    Partition Scheme: Default 8MB with spiffs
//    USB CDC on Boot:  Enabled
//    Port:             CWA USB-C port
//
//  REQUIRED LIBRARIES (Arduino Library Manager):
//    - arduinoFFT     by Enrique Conde Gomez
//    - SSD1306Ascii   by Bill Greiman
//    - SD             (built into ESP32 board package)
//
//  HOW TO USE — no button, no computer needed:
//
//  STEP 1 — SELECT REED MATERIAL:
//    After power-on, the display cycles through the 4 reed
//    types, showing each for 2 seconds:
//        Cane → PLA → Res → CF → Cane → ...
//    When your reed material appears, PLAY A SHORT SOUND
//    (tap the reed, knock on the table, say "hey") to
//    lock in that selection. The display confirms your choice.
//
//  STEP 2 — RECORD:
//    Display shows "Ready - play note". Play your sustained
//    note. The red LED lights up when the threshold is met
//    and recording begins. Display shows results when done.
//
//  STEP 3 — NEXT TRIAL:
//    Display returns to "Ready - play note" automatically.
//    Play another note for another trial of the same reed.
//
//  STEP 4 — CHANGE REED:
//    Press the ↻ (reset) button on the CWA to restart.
//    The selection cycle begins again from Cane.
//
//  REED MATERIALS:
//    Cane  = Traditional cane reed
//    PLA   = 3D printed PLA plastic
//    Res   = Formlabs V2 Draft resin (3D printed)
//    CF    = Nylon-12 carbon fiber (3D printed)
//
//  TRIGGER THRESHOLD:
//    TRIGGER_DBFS sets the minimum sound level to start
//    recording. -30 dBFS = moderate clarinet at arm's length.
//    Raise toward -20 if background noise triggers falsely.
//    Lower toward -40 if the reed won't trigger recording.
//
//  TIP: Always play the same written note (e.g. G4) across
//  all reed types for fair comparison. The display shows note
//  name and cents deviation to confirm the correct note.
// =============================================================

#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>
#include <driver/i2s.h>
#include <arduinoFFT.h>
#include <SD.h>
#include <SPI.h>

// --- Pin Definitions (CWA v2+ / ESP32-S3) ---
#define I2S_WS    43
#define I2S_SCK   44
#define I2S_SD    1

#define I2C_SDA   17
#define I2C_SCL   18
#define OLED_ADDR 0x3C

#define SD_SCK    36
#define SD_MISO   38
#define SD_MOSI   37
#define SD_CS     35

#define LED_RED   40    // HIGH = on

// --- Trigger Threshold ---
// Recording starts when sound exceeds this level.
// -30 dBFS = moderate clarinet at normal playing distance.
// Raise (e.g. -20) if background noise causes false triggers.
// Lower (e.g. -40) if the reed struggles to trigger recording.
#define TRIGGER_DBFS      -30.0
#define TRIGGER_THRESHOLD (int32_t)(8388607.0 * pow(10.0, TRIGGER_DBFS / 20.0))

// Selection trigger is more sensitive — just needs a tap or knock
#define SELECT_DBFS       -40.0
#define SELECT_THRESHOLD  (int32_t)(8388607.0 * pow(10.0, SELECT_DBFS / 20.0))

// How long each reed is displayed during the selection cycle
#define CYCLE_DISPLAY_MS  2000

// --- Reed Materials ---
const char* REED_LABELS[] = { "Cane", "PLA", "Res", "CF" };
const char* REED_NAMES[]  = {
  "Trad. Cane",
  "PLA Plastic",
  "Draft Resin",
  "Nylon-12 CF"
};
const int NUM_REEDS = 4;
int currentReed = 0;

// --- Audio Settings ---
#define SAMPLE_RATE    44100
#define FFT_SAMPLES    4096
#define NUM_HARMONICS  8
#define FREQ_MIN_HZ    130
#define FREQ_MAX_HZ    1600

// --- FFT and audio buffers — global to avoid stack overflow ---
// These arrays are large (16-32KB each). Declaring them locally
// inside a function overflows the ESP32-S3's 8KB task stack.
double   vReal[FFT_SAMPLES];
double   vImag[FFT_SAMPLES];
double   averaged[FFT_SAMPLES / 2];   // moved from analyzeReed()
int32_t  rawAudio[FFT_SAMPLES];       // moved from analyzeReed()
ArduinoFFT<double> FFT = ArduinoFFT<double>(vReal, vImag, FFT_SAMPLES, SAMPLE_RATE);

// --- Display ---
SSD1306AsciiWire oled;

// --- SD ---
File logFile;
const char* LOG_FILE = "/REED.CSV";
int sampleNumber = 0;
bool sdAvailable = false;

// --- State ---
enum State { SELECTING, READY, RECORDING };
State state = SELECTING;

// =============================================================
//  SETUP
// =============================================================
void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("=== Clarinet Reed Analysis ===");
  Serial.print("Record threshold: "); Serial.print(TRIGGER_DBFS);
  Serial.print(" dBFS  (raw: "); Serial.print(TRIGGER_THRESHOLD); Serial.println(")");
  Serial.print("Select threshold: "); Serial.print(SELECT_DBFS);
  Serial.print(" dBFS  (raw: "); Serial.print(SELECT_THRESHOLD); Serial.println(")");

  pinMode(LED_RED, OUTPUT);
  digitalWrite(LED_RED, LOW);

  Wire.begin(I2C_SDA, I2C_SCL);
  oled.begin(&Adafruit128x64, OLED_ADDR);
  oled.setFont(System5x7);
  oled.clear();

  showSplash();
  setupI2S();
  setupSD();

  // Show SD status on OLED so it's immediately visible
  oled.clear();
  oled.set1X();
  oled.println("  System Status");
  oled.println("----------------");
  oled.print("I2S mic:  OK");
  oled.println();
  oled.print("SD card:  ");
  oled.println(sdAvailable ? "OK" : "NOT FOUND");
  if (sdAvailable) {
    oled.print("Samples:  #");
    oled.println(sampleNumber);
  }
  delay(2500);

  // Begin in selection mode
  state = SELECTING;
  Serial.println("Selection mode — cycle will begin.");
}

// =============================================================
//  MAIN LOOP
// =============================================================
void loop() {
  switch (state) {

    case SELECTING:
      runSelectionCycle();
      break;

    case READY:
      // Waiting for a sustained note to trigger recording
      if (soundAbove(TRIGGER_THRESHOLD)) {
        state = RECORDING;
        digitalWrite(LED_RED, HIGH);
        showRecording();
        Serial.println("--- Triggered! Recording ---");
        analyzeReed();
        sampleNumber++;
        digitalWrite(LED_RED, LOW);
        delay(2000);          // leave results on screen

        // Flush I2S DMA buffers — clears any stale audio from
        // the recording so it doesn't immediately re-trigger
        flushI2S();

        showReadyScreen();    // same reed, ready for next trial
        state = READY;        // stay on this reed
      }
      break;

    case RECORDING:
      // analyzeReed() is blocking — this case is never reached
      // during analysis. Included for completeness.
      break;
  }
}

// =============================================================
//  SELECTION CYCLE
//  Displays each reed for CYCLE_DISPLAY_MS. If a sound above
//  SELECT_THRESHOLD is detected while a reed is displayed,
//  that reed is locked in and we move to READY state.
// =============================================================
void runSelectionCycle() {
  for (int i = 0; i < NUM_REEDS; i++) {
    currentReed = i;
    showCycleScreen(i);
    Serial.println("Showing: " + String(REED_LABELS[i]));

    unsigned long showStart = millis();
    bool selected = false;

    while (millis() - showStart < CYCLE_DISPLAY_MS) {
      if (soundAbove(SELECT_THRESHOLD)) {
        selected = true;
        break;
      }
    }

    if (selected) {
      Serial.println("Selected: " + String(REED_LABELS[currentReed]));
      showConfirmScreen();
      delay(1500);
      // Flush any audio from the selection tap so it doesn't
      // immediately trigger a recording in READY state
      flushI2S();
      showReadyScreen();
      state = READY;
      return;   // exit the cycle, stay on selected reed
    }
  }
  // If no selection made, cycle repeats automatically
}

// =============================================================
//  SOUND LEVEL CHECK (non-blocking single sample)
// =============================================================
bool soundAbove(int32_t threshold) {
  int32_t buf[1];
  size_t bytesRead;
  i2s_read(I2S_NUM_0, buf, sizeof(buf), &bytesRead,
           10 / portTICK_PERIOD_MS);
  return (abs(buf[0] >> 8) > threshold);
}

// =============================================================
//  FLUSH I2S DMA BUFFERS
//  Call after recording to discard stale audio data.
//  Without this, leftover loud samples in the DMA ring buffer
//  immediately re-trigger the next recording.
// =============================================================
void flushI2S() {
  i2s_zero_dma_buffer(I2S_NUM_0);
  int32_t dummy[64];
  size_t bytesRead;
  for (int i = 0; i < 20; i++) {
    i2s_read(I2S_NUM_0, dummy, sizeof(dummy), &bytesRead,
             10 / portTICK_PERIOD_MS);
  }
  Serial.println("I2S buffer flushed.");
}

// =============================================================
//  I2S SETUP
// =============================================================
void setupI2S() {
  i2s_config_t cfg = {
    .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate          = SAMPLE_RATE,
    .bits_per_sample      = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format       = I2S_CHANNEL_FMT_ONLY_RIGHT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count        = 8,
    .dma_buf_len          = 512,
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
  Serial.println("I2S initialized.");
}

// =============================================================
//  SD CARD SETUP — with CS pre-pull and retry loop
// =============================================================
void setupSD() {
  Serial.println("Initializing SD card...");

  // Pull CS HIGH before starting SPI — critical for SD cards.
  // Without this the card may not release the SPI bus.
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  delay(100);

  // Use a slower SPI clock for reliability (4MHz instead of default)
  // The CWA expansion port traces are short but SD cards can be
  // fussy at full speed during initialization.
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  SPI.setFrequency(4000000);
  delay(100);

  // Try up to 5 times
  for (int attempt = 1; attempt <= 5; attempt++) {
    Serial.print("SD attempt "); Serial.print(attempt); Serial.print("... ");
    if (SD.begin(SD_CS, SPI, 4000000)) {
      Serial.println("OK");
      sdAvailable = true;
      break;
    }
    Serial.println("failed, retrying...");
    SD.end();
    delay(500);
    // Re-pull CS high between attempts
    digitalWrite(SD_CS, HIGH);
    delay(100);
  }

  if (!sdAvailable) {
    Serial.println("ERROR: SD card not found after 5 attempts.");
    Serial.println("Check card is inserted and formatted FAT32.");
    oled.clear();
    oled.println("SD card");
    oled.println("NOT FOUND");
    oled.println();
    oled.println("Check card is");
    oled.println("inserted & FAT32");
    delay(3000);
    return;
  }

  // Print SD card info
  uint64_t cardSize = SD.cardSize() / (1024 * 1024);
  Serial.print("SD card size: "); Serial.print(cardSize); Serial.println(" MB");
  Serial.print("Card type: ");
  switch (SD.cardType()) {
    case CARD_MMC:  Serial.println("MMC");  break;
    case CARD_SD:   Serial.println("SD");   break;
    case CARD_SDHC: Serial.println("SDHC"); break;
    default:        Serial.println("Unknown"); break;
  }

  if (!SD.exists(LOG_FILE)) {
    Serial.println("Creating new " + String(LOG_FILE));
    logFile = SD.open(LOG_FILE, FILE_WRITE);
    if (!logFile) {
      Serial.println("ERROR: Could not create log file!");
      sdAvailable = false;
      return;
    }
    String hdr = "Sample#,Reed,Fundamental_Hz,Note,Cents_Dev,Peak_dBFS,Odd_Even_Ratio,";
    for (int h = 2; h <= NUM_HARMONICS + 1; h++) {
      hdr += "H" + String(h) + "_pct,";
    }
    hdr += "Brightness_Index";
    logFile.println(hdr);
    logFile.flush();
    logFile.close();
    Serial.println("Log file created successfully.");
  } else {
    Serial.println("Existing log file found, resuming...");
    logFile = SD.open(LOG_FILE, FILE_READ);
    if (logFile) {
      while (logFile.available()) {
        if (logFile.read() == '\n') sampleNumber++;
      }
      logFile.close();
      sampleNumber--;
      Serial.print("Resuming from sample #");
      Serial.println(sampleNumber);
    }
  }
}

// =============================================================
//  REED ANALYSIS
// =============================================================
void analyzeReed() {
  double freqRes = (double)SAMPLE_RATE / FFT_SAMPLES;
  int minBin = (int)(FREQ_MIN_HZ / freqRes);
  int maxBin = (int)(FREQ_MAX_HZ / freqRes);

  // averaged[] and rawAudio[] are global — reset averaged each call
  memset(averaged, 0, sizeof(averaged));
  double peakAmp = 0;

  for (int w = 0; w < 3; w++) {
    size_t bytesRead;
    i2s_read(I2S_NUM_0, rawAudio, sizeof(rawAudio), &bytesRead, portMAX_DELAY);
    for (int i = 0; i < FFT_SAMPLES; i++) {
      vReal[i] = (double)(rawAudio[i] >> 8);
      vImag[i] = 0.0;
      if (abs(vReal[i]) > peakAmp) peakAmp = abs(vReal[i]);
    }
    FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
    FFT.compute(FFTDirection::Forward);
    FFT.complexToMagnitude();
    for (int i = 0; i < FFT_SAMPLES / 2; i++) averaged[i] += vReal[i] / 3.0;
    delay(30);
  }

  double fundMag = 0;
  int fundBin = minBin;
  for (int i = minBin; i < maxBin; i++) {
    if (averaged[i] > fundMag) { fundMag = averaged[i]; fundBin = i; }
  }

  double fundHz   = fundBin * freqRes;
  String noteName = freqToNote(fundHz);
  double centsDev = getCentsDev(fundHz);
  double peakDB   = 20.0 * log10(peakAmp / 8388607.0);

  double oddEnergy  = fundMag;
  double evenEnergy = 0.0;
  double hPct[NUM_HARMONICS];
  double brightnessSum = 0.0;

  for (int h = 2; h <= NUM_HARMONICS + 1; h++) {
    int targetBin   = (int)((fundHz * h) / freqRes);
    int searchRange = max(2, (int)(fundBin * 0.08));
    double maxMag = 0;
    for (int b = targetBin - searchRange; b <= targetBin + searchRange; b++) {
      if (b > 0 && b < FFT_SAMPLES / 2 && averaged[b] > maxMag)
        maxMag = averaged[b];
    }
    hPct[h-2] = (maxMag / fundMag) * 100.0;
    brightnessSum += hPct[h-2] * h;
    if (h % 2 != 0) oddEnergy  += maxMag;
    else             evenEnergy += maxMag;
  }

  double oddEvenRatio = (evenEnergy > 0) ? (oddEnergy / evenEnergy) : 99.9;
  double brightness   = brightnessSum / NUM_HARMONICS;

  Serial.println("=== RESULTS ===");
  Serial.println("Reed:  " + String(REED_LABELS[currentReed]));
  Serial.print("Note:  "); Serial.print(noteName);
  Serial.print("  "); if (centsDev >= 0) Serial.print("+");
  Serial.print(centsDev, 1); Serial.println(" cents");
  Serial.print("Peak:  "); Serial.print(peakDB, 1); Serial.println(" dBFS");
  Serial.print("O/E:   "); Serial.println(oddEvenRatio, 3);
  Serial.print("Brt:   "); Serial.println(brightness, 2);
  for (int h = 0; h < NUM_HARMONICS; h++) {
    Serial.print("  H"); Serial.print(h+2);
    Serial.print(": "); Serial.print(hPct[h], 1); Serial.println("%");
  }

  showResults(noteName, centsDev, peakDB, oddEvenRatio, brightness);

  if (sdAvailable) {
    // Re-initialize SD before every write — guards against SPI
    // bus disruption caused by heavy I2S/FFT processing
    SD.end();
    SPI.end();
    delay(50);
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    delay(50);
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (!SD.begin(SD_CS, SPI, 4000000)) {
      Serial.println("ERROR: SD re-init failed on write!");
      showSDError();
    } else {
      // Make sure any previous handle is closed
      if (logFile) logFile.close();

      logFile = SD.open(LOG_FILE, FILE_APPEND);
      if (!logFile) {
        Serial.println("ERROR: Could not open " + String(LOG_FILE) + " for append!");
        showSDError();
      } else {
        // Build the row as a single string and write it all at once
        String row = "";
        row += String(sampleNumber)              + ",";
        row += String(REED_LABELS[currentReed])  + ",";
        row += String(fundHz, 3)                 + ",";
        row += noteName                          + ",";
        row += String(centsDev, 2)               + ",";
        row += String(peakDB, 2)                 + ",";
        row += String(oddEvenRatio, 3)           + ",";
        for (int h = 0; h < NUM_HARMONICS; h++) {
          row += String(hPct[h], 2) + ",";
        }
        row += String(brightness, 3);
        logFile.println(row);
        logFile.flush();   // force write to card before close
        logFile.close();
        Serial.println("Saved to SD: " + row);
      }
    }
  } else {
    Serial.println("SD not available — data not saved.");
  }
}

// =============================================================
//  DISPLAY SCREENS
// =============================================================
void showSplash() {
  oled.clear();
  oled.set2X();
  oled.println("  Reed");
  oled.println(" Analyst");
  oled.set1X();
  oled.println();
  oled.println("  Domino4 CWA v2+");
  delay(2000);
  oled.clear();
}

// Shown during selection cycle — large reed name, countdown bar
//
//  +--------------------------+
//  | SELECT REED              |
//  |                          |
//  |  > Cane                  |
//  |    Trad. Cane            |
//  |                          |
//  | Tap/knock to select      |
//  +--------------------------+
void showCycleScreen(int reedIndex) {
  oled.clear();
  oled.set1X();
  oled.println("   SELECT REED");
  oled.println("----------------");
  oled.print("> ");
  oled.set2X();
  oled.println(REED_LABELS[reedIndex]);
  oled.set1X();
  oled.println(REED_NAMES[reedIndex]);
  oled.println();
  oled.println("Tap/knock to select");
}

// Shown briefly after selection confirmed
void showConfirmScreen() {
  oled.clear();
  oled.set1X();
  oled.println("   SELECTED:");
  oled.println();
  oled.set2X();
  oled.println(REED_LABELS[currentReed]);
  oled.set1X();
  oled.println(REED_NAMES[currentReed]);
  oled.println();
  oled.println("Get ready...");
}

// Shown while waiting for note
void showReadyScreen() {
  oled.clear();
  oled.set1X();
  oled.print("Reed: ");
  oled.set2X();
  oled.println(REED_LABELS[currentReed]);
  oled.set1X();
  oled.println();
  oled.println("Play a note to");
  oled.println("start recording.");
  oled.println();
  oled.println("Reset to change reed");
}

// Shown while recording
void showRecording() {
  oled.clear();
  oled.set2X();
  oled.println();
  oled.println("RECORDING");
  oled.set1X();
  oled.println();
  oled.println("Hold note steady...");
}

// SD write error screen
void showSDError() {
  oled.clear();
  oled.set1X();
  oled.println("  SD WRITE ERROR");
  oled.println();
  oled.println("Data NOT saved.");
  oled.println("Check SD card.");
  delay(2000);
}

// Results screen
void showResults(String note, double cents, double db,
                 double oddEven, double brightness) {
  oled.clear();
  oled.set1X();
  oled.print(REED_LABELS[currentReed]);
  oled.print("  #"); oled.println(sampleNumber);
  oled.set2X();
  oled.print(note);
  oled.set1X();
  oled.print("  ");
  if (cents >= 0) oled.print("+");
  oled.print(cents, 1); oled.println("c");
  oled.print(db, 1);    oled.println(" dBFS");
  oled.print("O/E: ");  oled.println(oddEven, 3);
  oled.print("Brt: ");  oled.println(brightness, 2);
}

// =============================================================
//  FREQUENCY -> MUSICAL NOTE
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
//  CENTS DEVIATION from equal temperament
// =============================================================
double getCentsDev(double freq) {
  if (freq <= 0) return 0;
  double midiExact   = 12.0 * log2(freq / 440.0) + 69;
  double midiRounded = round(midiExact);
  return (midiExact - midiRounded) * 100.0;
}
