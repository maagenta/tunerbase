# Changelog

All notable changes to TunerBase are documented in this file.

The newest version comes first, with one heading per version:

- `## 1.2.0-dev`: being worked on. Changes are written here as they are made.
- `## 1.2.0 — 2027-01-31`: released on that date.

The sections inside each version follow [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the numbers follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html). [docs/releasing.md](docs/releasing.md) explains how to publish a release.

## 0.1.0 — 2026-12-18

### Added

- C++17 core with a C API (`src/tunerbase.h`): configuration, creation in library or caller memory, float and 16-bit processing in blocks of any size, results, string and chromatic modes, reference pitch, reset.
- Pipeline: decimation, Hamming window and portable FFT, harmonic salience with low-note boost, pitch refinement from the first 6 harmonics, adaptive noise floor, note state with hysteresis, pitch lock and transient hold, tuning policy with weighted median, smoothing, re-pluck detection, string confidence and in-tune hold time.
- Needle helper (`tb_needle_*`): a critically damped spring for smooth display.
- Tests: public API in C, FFT against a direct DFT, accuracy over 6 rate configurations, behaviour scenarios, and a check that processing never allocates.
- `test_samples`: checks detection against real guitar recordings, one WAV per note. The recordings are kept outside the repository, and the test is skipped without them.
- `tuner-cli`: a minimal command-line tuner using the microphone (`> A2  +1.2 cents`), with chromatic, guitar and bass modes. Audio capture through miniaudio v0.11.26 (public domain or MIT-0).
- `tuner-cli` ready to download from each GitHub release, for Linux, macOS, FreeBSD, OpenBSD and NetBSD.
- `wav_tuner` example to run the engine over WAV recordings; Arduino example (compiled against a stand-in core, not run on a board).
- Packaging files for Arduino, PlatformIO and ESP-IDF (structure only, untested).
- Apache License 2.0 (`LICENSE`).
- Documentation: README (English, with a Spanish translation in `README-ES.md`), getting started, configuration, API reference, embedded guide, how it works, architecture and contributing guide.
