# 1622. `std.audio` sound toolkit: FFT and STFT, limiter, loudness, resampler, pitch

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; audio
- **Spec rules:** `std.audio.16`-`std.audio.22` ([std-audio.md](../spec/std-audio.md))
- **Builds on:** [ADR 0009](0009-custom-tooling-policy.md), [ADR 0010](0010-no-llvm-backend.md)
- **Requested by:** the designer, for the AIL port of Lyric Studio, whose Python engine gets these tools from NumPy and ffmpeg (2026-12-19).

## Context

Lyric Studio's engine (limiter.py, vocalfx.py, vocalpolish.py, reference.py, release.py) uses NumPy's FFT and interpolation and ffmpeg's loudness meter and resampler. The port must match them and be at least as fast, without linking a C library (ADR 0010).

## Decision

Five modules written in AIL:

- `std.audio.fft` (std.audio.16-18): FFT of any length (Stockham radix 2, 3, 4, 5 and 7, generic 11 and 13, Bluestein otherwise), `rfft`/`irfft` with NumPy's semantics, reusable plans (`plan`, `real_plan`) because the STFT and YIN transform thousands of same-size blocks, `rfftfreq`, `hanning`/`hann`, and `stft`/`stft_mag`/`istft` with frames on all cores.
- `std.audio.limiter` (std.audio.19): limiter.py's look-ahead limiter, with two deliberate differences agreed with the port's vocal-effects lane: it holds on an equal block minimum (`<=`; limiter.py's `<` ripples about 0.6% at sr/64), and the minimum filter is cut at sample 0 (limiter.py lets peaks in the first look-ahead through unlimited).
- `std.audio.loudness` (std.audio.20): BS.1770-4 integrated LUFS, true peak by a 129-tap Kaiser sinc at 4x, `rms_db`.
- `std.audio.resampler` (std.audio.21): Kaiser-sinc `to_rate`; `stretch` and `linear` are `np.interp`.
- `std.audio.pitch` (std.audio.22): YIN pitch tracking (`track_f0`) and pitch shift.

Everything is float64: the app mixes float32 and float64, and float64 matches the float64 results and is never less exact.

## Consequences

Checked against NumPy (FFT error at most 2e-15 over 38 lengths, primes included), ffmpeg's ebur128 (LUFS to 0.01) and the app's own code (limiter 4.5e-10, stretch bit-identical, YIN the same voiced frames). On 4 cloud x86-64 cores each tool is faster than its Python or ffmpeg twin. The true-peak reading differs from ffmpeg's on synthetic edge cases (closer to the real peak on a sine at fs/4).

## Rejected alternatives

- FFTW, libsamplerate, libebur128: C libraries (ADR 0009, ADR 0010).
