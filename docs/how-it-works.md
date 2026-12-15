# How it works

> **Status: version 0.1.0.** Constants marked *provisional* are starting values, to be confirmed or changed by testing with real recordings.

A tuner has two jobs: find the pitch of a string, and show it in a way that a person can follow. The first is signal processing; the second is mostly about **stability**. Most of the work in TunerBase goes into the second.

```
audio ──► input & decimation ──► window + FFT ──► magnitudes ─────────────┐
                                                      │                    │
                                     low-note boost (as it is read)        │
                                                      ▼                    ▼
                              harmonic salience ──► note state ──► pitch refinement
                                       │                 ▲                 │
                                       ▼                 │                 ▼
                                  noise floor ───────────┘          tuning policy ──► tb_result
```

---

## 1. Input

Audio arrives in blocks of any size. The engine collects it into overlapping frames: by default about 0.09 s long, with a new analysis every 0.045 s (about 22 per second). If an analysis rate lower than the input rate is configured, the input is low-pass filtered and decimated first.

## 2. Spectrum

Each frame is multiplied by a Hamming window (`0.54 − 0.46·cos`), which reduces the leakage of a strong partial into neighbouring frequencies. It is then zero-padded to twice its length and transformed with an FFT. The magnitude of each frequency bin is kept.

## 3. Harmonic salience: choosing the note

A plucked string is not a single frequency: it is a fundamental plus harmonics at 2×, 3×, 4×… that frequency. Often the fundamental of a low string is **weaker** than its second or third harmonic, especially through a small microphone. A tuner that picks the strongest peak of the spectrum therefore jumps to the octave or the fifth.

Instead, TunerBase scores every **candidate note**: a grid of fundamentals 20 cents apart, from `min_hz` to `max_hz`. For each candidate, it looks where its harmonics should be (up to 19 harmonics) and adds up the energy there, with a weight of `1/√h` for harmonic h (*provisional*). That score is the **salience**.

- The true fundamental gets the highest salience, because all its harmonics line up.
- The octave above gets only every second harmonic; the octave below expects energy in between that is not there.
- Each harmonic is measured as the **minimum over 3 adjacent bins**, not the maximum. A real partial is wide enough to raise all three; a single noise spike, or the skirt of a neighbouring partial, is not, so it barely counts.
- For high harmonics, the 3-bin window may slide within half a grid step of the expected position, because a small misalignment between the candidate and the true pitch grows with the harmonic number.

The salience only has to **choose the right note**. In tests over 6 sample-rate configurations, 12 notes from 41 Hz to 1318 Hz and 5 detunings each, it never chose a wrong note, including with the fundamental attenuated to 10 %.

## 4. Low-note boost

Phone and laptop microphones, and the small MEMS microphones used on boards, roll off below roughly 100–150 Hz. The low E of a guitar (82 Hz) and the strings of a bass come in weaker than they sound. A smooth gain curve (about 1.6× at 82 Hz, 2.6× at 41 Hz, *provisional*) raises the low part of the spectrum to compensate.

The gain is applied to the spectrum **as the salience reads it**, never to the salience of low candidates. Boosting low candidates would also boost false subharmonics, which collect their salience from higher partials.

## 5. Pitch refinement: measuring the frequency

Once the note is chosen, its exact frequency is measured from the spectrum itself. For each of the first 6 harmonics, the engine finds the spectral peak near the expected position and locates its top between bins with a parabola fitted to the logarithm of the magnitudes, which is close to exact for the shape of a Hamming-windowed partial. Each harmonic gives an estimate of the fundamental (its frequency divided by h); the estimates are averaged, weighted by their strength.

Using several harmonics makes the measurement robust when the fundamental is weak, and averaging reduces the error further. In synthetic tests the error stays below 1 cent at all sample rates.

## 6. Noise floor

Every room has background noise: a fan, traffic, a computer. The engine keeps an estimate of the noise level for each candidate, as a slow exponential average with a half-life of 5 s by default. The first half second uses a plain running mean, so the estimate settles quickly when the engine starts.

While a note is sounding, **or still stabilising**, the candidates around its harmonics and main subharmonics are **frozen**: they are not updated. Otherwise a long note would slowly be learned as "noise", and a note that is already ringing when the engine starts would never be detected.

Everything later is measured **relative to this floor**, so the tuner behaves the same in a quiet room and next to a fan.

## 7. Note state

This stage decides whether a note is sounding, and which. It is where the readings stop flickering.

| mechanism | default | effect |
|---|---|---|
| **on threshold** | 2.0 × noise floor | a note must clearly stand out from the noise to start |
| **off threshold** | 1.3 × noise floor | once on, it stays on until it drops well below the start level. The gap between the two (hysteresis) prevents flickering as the string decays |
| **relative threshold** | 0.4 × recent maximum | a note must also be reasonably strong compared with recent notes |
| **minimum stable time** | 0.25 s | nothing is shown until the pitch has stayed put for this long. Short noises never reach the screen |
| **pitch lock** | ±⅓ octave | once a note is stable, the engine only searches near the current pitch, so a harmonic or a noise peak elsewhere cannot steal the reading |
| **lock hold** | 0.8 × the strongest peak | the locked note keeps the lock as long as it remains reasonably strong, even while the string fades |
| **break** | a 4 % jump | a sudden jump in pitch (about two-thirds of a semitone) means another string was played: the lock is released |
| **transient hold** | 1 analysis | the first jump is ignored for one analysis (45 ms). A pick attack is broadband for about that long; if the pitch comes back, the note never drops out |

All values are *provisional*.

## 8. Tuning policy

The last stage turns a stable pitch into what the user sees.

- **Weighted median.** The last 7 pitches are combined with a median weighted by their level, which discards outliers that an average would let through.
- **Smoothing.** The displayed pitch moves a quarter of the way towards each new median (`0.75 × previous + 0.25 × new`), which removes small jitter.
- **Restarts.** Smoothing starts over, instead of sliding, on a new note, on a **re-pluck** (the level more than doubles while the note is on) and on a jump of more than 70 cents. Smoothing should hide jitter, not delay real changes: after re-plucking a string, the new pitch shows within about 0.12 s.
- **String confidence** (string mode). The string is chosen afresh at every new note. During a note, a counter rises while the same string keeps sounding and falls when another one appears, so a single bad analysis cannot switch strings.
- **In tune.** A note is declared in tune only after staying within `in_tune_cents` for `in_tune_seconds`. A string passing through the right pitch while you turn the peg does not flash "in tune".

## 9. Display

The engine produces about 22 readings per second. A screen refreshes at 60 or more, so a needle drawn only at the readings moves in visible steps. The optional needle helper interpolates with a critically damped spring: it moves quickly towards each new reading and settles without overshoot. That last step adds no information, but it is what makes the tuner feel fluid.

---

## Why the result is stable, in short

1. **Harmonics instead of peaks** to choose the note: no octave or fifth errors.
2. **Several harmonics** to measure the frequency: sub-cent accuracy, even with a weak fundamental.
3. **Everything relative to an adaptive noise floor:** the same behaviour in any room.
4. **Hysteresis, minimum stable time, pitch lock and transient hold:** no flicker, no false notes, no dropouts on a re-pluck.
5. **Median and smoothing, with restarts:** steady numbers that still follow real changes immediately.
6. **Confidence and an in-tune hold time:** no premature "in tune" and no string switching on a single bad analysis.
7. **A spring on the needle:** smooth motion between readings.

## Measured behaviour

From the test suite (`tests/`), with synthetic tones and noise:

| behaviour | result |
|---|---|
| wrong notes (6 rate configurations × 12 notes × 5 detunings) | 0 |
| worst error, default window | 0.92 cents (48 kHz), ≤ 0.42 cents at the other rates |
| worst error, bass configuration (0.15 s window) | 0.36 cents |
| fundamental attenuated to 10 % | correct note, ≤ 0.84 cents |
| stiff strings (inharmonicity B = 10⁻⁴) | ≤ 1.6 cents |
| time to show a new note | 0.31 s |
| time to show another string | 0.34 s |
| re-pluck: dropouts / time to new reading | 0 / 0.12 s |
| jitter of a sustained reading | 0.02 cents |
| white noise or silence | never shows a note |

Synthetic tests are only a first check. Real recordings of guitars and basses are needed to confirm the provisional constants.
