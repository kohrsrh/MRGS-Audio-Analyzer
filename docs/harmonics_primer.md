# Understanding Harmonics & the FFT

*A primer for understanding your data — from vibrating reeds to spreadsheet numbers.*

---

## 1. What Is a Sound Wave?

When you blow through a clarinet, the reed vibrates — it flaps open and closed many times per second. Each flap pushes a pulse of compressed air down the bore of the instrument. Those pulses travel through the air as a **sound wave**: a repeating pattern of high-pressure and low-pressure regions moving outward from the bell.

The number of times the reed flaps per second is the **frequency** of the note, measured in **hertz (Hz)**. One hertz equals one cycle per second. A4 — the A above middle C — vibrates at **440 Hz**, meaning the pressure pattern repeats 440 times every second. Lower notes have lower frequencies; higher notes have higher frequencies.

**Key vocabulary:**
- **Frequency (Hz)** — how many times per second a wave repeats
- **Amplitude** — how strong (loud) the wave is
- **Waveform** — the shape of the wave when you plot pressure against time
- **Period** — the time for one complete cycle (Period = 1 ÷ Frequency)

---

## 2. Why Real Instruments Don't Sound Like Sine Waves

A perfect, pure tone is a **sine wave** — a smooth, single-frequency oscillation. In real life, almost no musical sound is a pure sine wave. The reed doesn't vibrate in one simple motion; it vibrates in many overlapping motions simultaneously.

Think of it like ripples on a pond when you toss a pebble versus when you throw in a whole handful of pebbles at once. The ripples add together into a complicated, irregular pattern. Musical instruments do the same thing with air pressure. The result is a **complex waveform** that contains energy at many different frequencies all at the same time.

Those multiple simultaneous frequencies are called **harmonics** (also called *partials* or *overtones*). They are what give each instrument its distinctive sound colour — what musicians call **timbre** (pronounced TAM-ber) and scientists call **spectral content**.

> **Why does a clarinet sound different from a flute, even on the same note?**
> They are playing the same fundamental frequency — the same pitch — but the energy is distributed differently across the harmonics. The clarinet has strong odd harmonics; the flute is dominated by its fundamental. Your ears detect that difference in harmonic balance and identify it as a different instrument.

---

## 3. The Harmonic Series

When a musical instrument plays a note at frequency *f*, the harmonics that appear are integer multiples of that frequency:

| Harmonic | Frequency | Interval above fundamental |
|----------|-----------|---------------------------|
| H1 (fundamental) | f | — |
| H2 | 2f | 1 octave |
| H3 | 3f | Octave + perfect fifth |
| H4 | 4f | 2 octaves |
| H5 | 5f | 2 octaves + major third |
| H6 | 6f | 2 octaves + perfect fifth |
| H7 | 7f | ~2 octaves + minor seventh |
| H8 | 8f | 3 octaves |
| H9 | 9f | 3 octaves + major second |

For A4 (440 Hz), this gives harmonics at 440, 880, 1320, 1760, 2200… Hz.

Together, H1 through H9 (and beyond) are called the **harmonic series** or **overtone series**. Every pitched musical instrument produces some subset of this series. The relative loudness (amplitude) of each harmonic is what creates the instrument's tonal signature — its timbre.

---

## 4. The Clarinet's Special Physics

The clarinet has two acoustical properties that make it unique, and both show up directly in your data:

### 4a. Odd Harmonics Dominate

A clarinet's **cylindrical bore**, combined with its **single-reed mouthpiece**, behaves as a **closed-open tube**. The physics of standing waves in a closed-open tube suppresses even harmonics (H2, H4, H6, H8…) and amplifies odd harmonics (H1, H3, H5, H7…). This is why the clarinet has its characteristic hollow, woody quality — it is missing overtones that most other instruments have.

Your `Odd_Even_Ratio` column measures exactly this. A high ratio (greater than ~3) is the acoustic fingerprint of a clarinet-type response. If a reed material alters the bore-reed interaction, you would expect the ratio to shift.

> **Compare to a square wave:**
> Mathematically, a perfect square wave also contains only odd harmonics. This is not a coincidence — the clarinet's periodic open-close reed action creates a pressure pulse pattern that resembles a square wave more than a sine wave. This is what gives the clarinet its unique voice.

### 4b. Register Break at the 12th

Most woodwinds overblow at the **octave** (doubling frequency, jumping to H2). Clarinets overblow at the **12th** — a jump of an octave plus a perfect fifth — which is the 3rd harmonic (H3). This quirk comes directly from the odd-harmonic physics of the cylindrical bore. It also means the clarinet has a wider gap between its lower register (the *chalumeau*) and upper register (the *clarion*) than most other instruments.

---

## 5. Brightness Index — What Does It Mean?

In acoustics, **brightness** refers to how much high-frequency content a sound has relative to its lower-frequency content. A bright sound has strong upper harmonics; a dark or warm sound has weak upper harmonics.

Your `Brightness_Index` is calculated as:

```
Brightness_Index = 100 × (H4 + H5 + H6 + H7 + H8 + H9 magnitudes)
                         ÷ (H1 + H2 + H3 + H4 + H5 + H6 + H7 + H8 + H9 magnitudes)
```

In plain language: **what fraction of the total harmonic energy lives in the upper harmonics (4th and above)?**

- **High Brightness_Index (above ~30):** the sound is bright, edgy, cutting, or nasal. More upper partials are active.
- **Low Brightness_Index (below ~10):** the sound is warm, round, full, or hollow. Energy is concentrated in the fundamental and H2/H3.

Brightness matters for reed comparison because stiffer, denser, or more rigid materials tend to damp high-frequency vibrations differently than softer or more elastic ones. Your data will tell you which direction each material pushes the tone.

---

## 6. How the Device Measures All This — the FFT

The microphone records thousands of air-pressure values per second. This is the raw **audio signal** — a waveform. But the waveform shows you pressure over time; it does not directly show you which frequencies are present or how loud each one is.

To find the frequency content, the device runs an algorithm called the **Fast Fourier Transform (FFT)**. The FFT decomposes a complex waveform into its component sine waves — essentially the reverse of the "throwing pebbles in a pond" process. The result is a **spectrum**: a list of every frequency present in the signal and the amplitude (energy) at each frequency.

> **Analogy: a musical prism.** Ordinary light looks white, but a glass prism splits it into a rainbow by separating each wavelength. The FFT does the same thing to sound: it splits a complex waveform into its component frequencies. The spectrum is the rainbow.

### 6a. FFT Settings in This Experiment

| Parameter | Value | Meaning |
|-----------|-------|---------|
| Sample rate | 44,100 Hz | Pressure is measured 44,100 times per second |
| FFT window size | 4,096 samples | Each analysis uses one block of 4,096 measurements |
| Frequency resolution | ~10.8 Hz/bin | Smallest frequency difference the FFT can distinguish |
| Windows averaged | 3 | Three consecutive windows averaged for stability |

### 6b. From Spectrum to Harmonic Values

Once the FFT spectrum is computed, the sketch:
1. Finds the loudest peak between 130–1600 Hz → this is the **fundamental (H1)**
2. Calculates expected frequency of each harmonic (2×H1, 3×H1, etc.)
3. Sums FFT magnitude in a small band of bins around each predicted harmonic frequency
4. Derives all CSV columns from those per-harmonic energy values

---

## 7. Harmonic Profiles of Common Instruments

| Instrument | H1 (fund.) | H2 | H3 | H4 | H5+ |
|------------|-----------|----|----|-----|-----|
| Pure sine wave | strong | 0 | 0 | 0 | 0 |
| Square wave | strong | 0 | strong | 0 | alternating |
| Clarinet (theoretical) | strong | weak | strong | weak | alternating odd/even |
| Clarinet (real, cane) | strong | moderate | strong | weak | decreasing |
| Flute | strong | moderate | weak | weak | weak |
| Violin (bowed) | strong | strong | strong | strong | significant |

> *The "theoretical clarinet" is the prediction from cylindrical bore physics. Real clarinets deviate because of finger holes, bell flare, reed flexibility, and the player's embouchure — which is exactly what your experiment is investigating.*

---

## 8. What to Look For in Your Data

When comparing reed materials, focus on these questions:

1. Does the **Odd_Even_Ratio** stay consistently high for all materials, or does one material break the clarinet's characteristic odd-harmonic dominance?
2. Does **Brightness_Index** vary between materials? A significantly higher value suggests that reed excites upper harmonics more effectively — possibly due to differences in stiffness, density, or internal damping.
3. Are **H2 and H4** (the even harmonics) notably higher for any material? That would weaken the clarinet's characteristic hollow tone.
4. Is **Fundamental_Hz** stable across trials? Does one material make intonation harder to control? **Cents_Dev** will show this.
5. Is **Peak_dBFS** consistent? If trials for one material are significantly quieter, the player may have been compensating for a stiffer or weaker reed — which is itself a useful finding to discuss.

---

## For Your Science Fair Presentation

You can describe your methodology like this:

> *"We used a Fast Fourier Transform (FFT) to decompose recorded clarinet notes into their harmonic components. For each trial, we measured the fundamental frequency, the relative energy of the first nine harmonics, the odd-to-even harmonic energy ratio, and a Brightness Index representing the proportion of spectral energy carried by the upper partials (H4–H9). These metrics allowed us to characterise each reed material's effect on tonal spectral content independently of the player's pitch or dynamic variation."*
