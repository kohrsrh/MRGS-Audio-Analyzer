# REED.CSV — Data Dictionary

Every row in `REED.CSV` is one recording trial: a single sustained note played on the clarinet with the reed material named in that row. The device runs three consecutive FFT windows, averages the spectra, and extracts the values below.

**FFT settings:** 4096-point window, 44,100 Hz sample rate → ~10.8 Hz frequency resolution. Three windows averaged per trial.

---

## Column Reference

| Column | Unit | Typical Range | Description |
|--------|------|---------------|-------------|
| `Sample#` | integer | 1, 2, 3… | Sequential trial counter. Persists across power cycles — the sketch reads the last row on boot and resumes from there. |
| `Reed` | text label | Cane / PLA / Res / CF | Reed material. Cane = traditional cane; PLA = 3D-printed polylactic acid (FDM); Res = Formlabs Draft Resin V2 (SLA); CF = Nylon-12 carbon-fibre (SLS). |
| `Fundamental_Hz` | Hz | 130–1600 | Frequency of the loudest spectral peak in the search window. This is the perceived pitch. |
| `Note` | text | e.g. A4, D#5 | Nearest equal-temperament note name. A4 = 440 Hz reference. Octave numbering: middle C = C4. |
| `Cents_Dev` | cents (¢) | −50 to +50 | Deviation from nearest equal-temperament pitch. 100 cents = 1 semitone. Negative = flat, positive = sharp. |
| `Peak_dBFS` | dBFS | −40 to −10 | Loudest sample in the recording window, relative to digital full scale. All values negative; closer to 0 = louder. Use to check whether playing volume was consistent across trials. |
| `Odd_Even_Ratio` | dimensionless | 1.0–20+ | Energy in odd harmonics (H1,H3,H5,H7,H9) divided by energy in even harmonics (H2,H4,H6,H8). Clarinets suppress even harmonics due to cylindrical bore physics; a higher ratio is a more clarinet-like spectrum. |
| `Brightness_Index` | dimensionless | 5–60 | Percentage of total harmonic energy (H1–H9) carried by the upper harmonics H4 through H9. Formula: `100 × (H4+H5+H6+H7+H8+H9 magnitudes) / (H1+…+H9 magnitudes)`. High = bright/nasal tone. Low = warm/hollow tone. |
| `H2_pct` | % | 0–40 | Energy of the 2nd harmonic (2× fundamental) as % of total H1–H9 energy. Note: H1 is included in the denominator but not shown as its own column because it always dominates. |
| `H3_pct` | % | 0–30 | Energy of 3rd harmonic (3× fundamental) as % of total H1–H9 energy. |
| `H4_pct` | % | 0–20 | Energy of 4th harmonic as % of total H1–H9 energy. |
| `H5_pct` | % | 0–20 | Energy of 5th harmonic as % of total H1–H9 energy. |
| `H6_pct` | % | 0–15 | Energy of 6th harmonic as % of total H1–H9 energy. |
| `H7_pct` | % | 0–10 | Energy of 7th harmonic as % of total H1–H9 energy. |
| `H8_pct` | % | 0–10 | Energy of 8th harmonic as % of total H1–H9 energy. |
| `H9_pct` | % | 0–10 | Energy of 9th harmonic as % of total H1–H9 energy. At fundamentals above ~800 Hz, H9 may exceed the 1600 Hz search ceiling and will be 0%. |

---

## Notes on Interpretation

**Harmonic percentages** (H2–H9) sum to less than 100% because H1 is included in the denominator but excluded from the percentage columns. The percentages describe the distribution of overtone energy, not total energy.

**Odd_Even_Ratio** uses raw FFT magnitudes before percentage normalisation, so it is independent of overall loudness.

**Brightness_Index** is the single best predictor of perceived tonal brightness. It captures how much energy lives in the upper partials regardless of the overall level.

**Cents_Dev** formula: `MIDI = 69 + 12 × log₂(Hz / 440)`. The fractional part × 100 gives cents deviation.

---

## Reed Material Key

| Code | Material | Process |
|------|----------|---------|
| Cane | Traditional cane reed | Natural — control/reference |
| PLA | Polylactic Acid | FDM 3D printing |
| Res | Formlabs Draft Resin V2 | SLA 3D printing |
| CF | Nylon-12 with carbon-fibre fill | SLS 3D printing |

---

## Recording Conditions

- **Trigger threshold:** −30 dBFS — recording starts when mic level exceeds this
- **Selection trigger:** −40 dBFS — tap/knock above this locks in reed selection
- **Microphone:** TDK ICS-43434 MEMS I²S, right channel, ISA xChip
- **Harmonic search window:** 130–1600 Hz
