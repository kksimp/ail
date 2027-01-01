# Standard library: `std.audio` sound

Chapter key: `std`

> **Status:** Draft (ADR 0949). Part 1 (clips,
> mixing, WAV) is written in AIL in `std/audio/audio.ail` and tested by
> `tests/cases/std_audio.ail`; the file writers are `std/audio/wav.ail`,
> `std/audio/flac.ail` and `std/audio/mp3.ail` (tests `std_audio_wav`, `std_audio_flac_encode`, `std_audio_mp3`). Part 2 (devices) is built for macOS.

**std.audio.1** — `use std.audio` imports a standard module written in AIL.
A `Clip` has `rate` (Hz), `channels` and `samples`: interleaved floats in
`-1.0..1.0`. Sound is plain data, so an agent can build, inspect and test it
without a device.

**std.audio.2** — `frames(c)` is `samples.len() / channels`; `duration_ms(c)`
is `frames * 1000 / rate`.

**std.audio.3** — `silence(rate, channels, ms)` and `tone(freq, ms, rate, amp)`
(mono sine) make clips.

**std.audio.4** — `gain(c, g)` scales; `peak(c)` is the largest absolute sample.

**std.audio.5** — `concat(a, b)` and `mix(a, b)` need equal rate and channels,
else `AudioError`. `mix` sums, clamps to `-1.0..1.0`, and lasts as long as the longer clip.

**std.audio.6** — `to_mono(c)` averages channels; `resample(c, rate)` is linear.

**std.audio.7** — `decode_wav(b bytes) Clip ! AudioError` reads RIFF/WAVE
integer PCM of 8, 16, 24 or 32 bits and IEEE float of 32 or 64 bits, with a
plain or a `WAVE_FORMAT_EXTENSIBLE` format chunk; other chunks are skipped.
An integer is divided by 2^(bits-1) (8-bit is unsigned around 128).
`encode_wav(c) bytes` writes 16-bit PCM, clamping; `std.audio.wav` writes the
other kinds (std.audio.23). *(ADR 1623)*

**std.audio.8** — `to_pcm16(c) bytes` is the clip as raw little-endian 16-bit
PCM, interleaved, clamped; `from_pcm16(b, rate, channels) Clip` is the reverse.

**std.audio.11** — `decode_flac(b bytes) Clip ! AudioError` reads a FLAC file
of 8 to 24 bits per sample: constant, verbatim, fixed and LPC subframes,
rice residuals, and the stereo modes (left/side, side/right, mid/side). The
CRCs and the MD5 are not checked. Other data fails with `AudioError`. *(ADR 0974)*

## Files

**std.audio.23** — `use std.audio.wav`. `encode(c Clip, k Kind) bytes` writes
a WAV file of `enum Kind` `Int16`, `Int24`, `Int32` or `Float32` (`bits(k)` is
16, 24, 32, 32). An integer sample is `c` times 2^(bits-1), rounded to the
nearest integer (ties to even) and clamped to the kind's range; a `Float32`
sample is the `f32` nearest `c`, unclamped. The layout is FFmpeg's: a 16-byte
`fmt ` chunk for 16-bit PCM of at most two channels and 48 kHz, otherwise
`WAVE_FORMAT_EXTENSIBLE` with FFmpeg's default speaker mask for 1 to 8
channels (0 above), a `fact` chunk for float, and a pad byte after odd data.
So a file is byte for byte the one `ffmpeg -c:a pcm_s16le|pcm_s24le|pcm_s32le|pcm_f32le
-bitexact` writes from the same samples on the grid. *(ADR 1623)*

**std.audio.24** — `encode16_dither(c, seed int) bytes` is `encode(c, Int16)`
with high-passed triangular dither added before rounding: per channel, the
difference of two successive uniform values in -0.5..0.5 steps from a 31-bit
linear congruential generator started at `seed`, so a seed always gives the
same file. *(ADR 1623)*

**std.audio.25** — `use std.audio.flac`. `encode(c Clip, bits int) bytes ! AudioError`
writes a FLAC file of 8 to 24 bits per sample, 1 to 8 channels and rates up
to 655350 Hz; anything else is an `AudioError`. Samples are quantized as
std.audio.23 does. The stream is STREAMINFO (with the MD5 of the samples) and
frames of 4096 samples (the last shorter), each with its CRC-8 and CRC-16.
`decode_flac` (std.audio.11) and every FLAC decoder read it back to the same
integers. *(ADR 1623)*

**std.audio.26** — The encoder's choices match libFLAC and FFmpeg at their
default level: per subframe the smallest of constant, verbatim, the best fixed
predictor (by the sum of absolute residuals) and LPC up to order 8 from the
Welch-windowed autocorrelation (Levinson-Durbin, order chosen by the
predicted error, 15-bit coefficients); shared low zero bits are removed;
residuals are Rice coded in up to 2^8 partitions (parameter by the sum
estimate). A stereo frame is left/right, left/side, side/right or mid/side,
picked by the order-2 residual sums as FFmpeg picks it. Frames are encoded
on all cores; the output does not depend on the number of cores. *(ADR 1623)*

**std.audio.27** — `use std.audio.mp3`. `encode(c Clip, kbps int) bytes ! AudioError`
writes an MPEG-1 Layer III file at a constant `kbps` of 32, 40, 48, 56, 64,
80, 96, 112, 128, 160, 192, 224, 256 or 320, from a mono or stereo clip at
32, 44.1 or 48 kHz; any other rate, channel count or bit rate is an
`AudioError` (resample first). Stereo is joint stereo: each frame is
left/right or mid/side, whichever needs fewer bits for the same allowed
noise. Lines above a cutoff that rises with the bit rate (11 kHz at 64k
stereo, 20.1 kHz at 320k) are not coded. *(ADR 1628)*

**std.audio.28** — The file is an ID3v2.3 tag holding one `COMM` frame
`iTunSMPB` (priming samples, padding samples and the clip's frame count, as
iTunes writes them), then an `Info` frame (a Xing header: frame count, file
bytes, a 100-entry seek table), then the audio frames. A decoder outputs
1057 samples of delay before the clip (528 in the encoder, 529 in the
decoder's filterbank) and pads the end to whole frames of 1152; players
that read `iTunSMPB` trim both. *(ADR 1628)*

**std.audio.35** — The encoder: the standard's polyphase filterbank and MDCT
with long, start, short and stop blocks (short on an attack, a 12x jump in
the energy of a 96-sample piece); a masking model per scalefactor band
(Bark spreading, tonality from spectral peaks, the threshold of hearing);
an outer loop that raises the scalefactors of bands whose noise passes the
allowed noise, and once none passes, of the bands within 3 dB of the worst,
while the inner loop finds the global gain that fits the granule's bits;
the bits of a frame shared by perceptual entropy and the leftover by coded
lines, with a bit reservoir of up to 511 bytes. Everything but the bit
budgets and the frame layout runs on all cores; the output does not depend
on the number of cores. *(ADR 1628)*

**std.audio.37** — `decode(b bytes) Clip ! AudioError` (in `std.audio.mp3`) reads
an MPEG-1, 2 or 2.5 Layer III file: 8 to 48 kHz, mono or stereo (mid/side
and intensity stereo), constant, variable or free-format bit rate. An ID3v2
tag at the start, bytes before the first frame and an ID3v1 tag at the end
are skipped. The gapless numbers of a LAME tag (in the first frame's Xing or
`Info` header, as FFmpeg reads them: delay + 529 samples skipped, the length
from the frame count less delay and padding), else of an `iTunSMPB` comment
(std.audio.28), trim the clip; without either every decoded sample is kept.
A frame whose bit reservoir lies before the stream (a cut file) decodes as
silence; a cut last frame decodes with zeros for its missing bytes. A frame
in another channel mode than the first is doubled (mono) or averaged
(stereo) to the first frame's channel count. No Layer III frame is an
`AudioError`; Layers I and II are not read. *(ADR 1645)*

**std.audio.38** — `use std.audio.aac`: `decode_m4a(b bytes) Clip ! AudioError`
decodes the first AAC track of an MP4 or M4A file and `decode_adts(b bytes)
Clip ! AudioError` an ADTS stream (`.aac`; an ID3v2 tag before it is
skipped). AAC-LC only (object type 2, 1024-sample frames), mono or stereo,
8 to 96 kHz: long and short windows, sine and KBD shapes, mid/side and
intensity stereo, noise substitution (a fixed generator, so the noise is not
FFmpeg's but has its band energy), pulse data and TNS. HE-AAC (SBR, PS), LTP,
main and SSR profiles and more than two channels are an `AudioError`. In an
M4A the first edit of the edit list skips its start (the encoder's priming)
and keeps its duration, to the sample where that is the end of the track (the
edit list often counts whole milliseconds); without an edit list an `iTunSMPB`
tag does; ADTS keeps every sample. `use std.media.mp4`: `read(b bytes) Movie ! ReadError`
lists a file's tracks: handler, sample entry, timescales, audio rate and
channels, the esds object type and decoder configuration (or the avcC box),
every sample's offset and size, and the first edit; fragmented files are a
`ReadError`. `use std.audio.tags`: `read(b) Tags` (ID3 for MP3, the iTunes
item list for MP4), `id3(b)` (ID3v2.2-2.4 and ID3v1; text in ISO-8859-1,
UTF-16 or UTF-8; unsynchronisation undone; compressed and encrypted frames
skipped) and `mp4(b)` give title, artist, album, album artist, genre, year,
track number, comment, lyrics, the cover picture and every text field by
key, several values joined by `; `; reading never fails. *(ADR 1646)*

**std.audio.42** — `use std.audio.ogg`: `decode(b bytes) Clip ! AudioError`
reads an Ogg file (RFC 3533) whose first sound stream is Vorbis I, Opus
(RFC 7845, at 48 kHz) or FLAC. `info(b) Info ! AudioError` gives its `codec`,
`rate`, `channels` and `frames` without decoding, and `comments(b)` its tags as
`(KEY, value)` with keys in capitals. The page positions trim the clip: a first
page that ends before its packets do cuts the start, the last page cuts the
end, and Opus drops its pre-skip and applies its header gain. Streams joined
one after another are read through when their rates and channel counts agree,
else they are an error; of streams that play together the first counts. Vorbis
channels are put in WAV order. An Opus packet that can't be decoded is silence
of its length. Vorbis floor type 0, Opus with more than two channels and Speex
are an `AudioError`. `use std.audio.vorbis` has the Vorbis decoder alone, for
packets from another container: `setup`, `Setup.block` and `decode`.
*(ADR 1695)*

**std.audio.43** — `use std.audio.aiff`: `decode(b bytes) Clip ! AudioError`
reads AIFF and AIFF-C: integers of 1 to 32 bits (`NONE`, `twos`, `in24`,
`in32`; little-endian `sowt`, `42ni`, `23ni`; unsigned `raw `), floats (`fl32`,
`fl64`) and G.711 (`ulaw`, `alaw`); other compression is an `AudioError`.
`head(b)` gives the format and where the samples are, `chunks(b)` every chunk
as `(name, start, end)`, and `is_aiff(b)` tests the first bytes. *(ADR 1695)*

**std.audio.44** — `use std.audio.alac`: `decode_m4a(b bytes) Clip ! AudioError`
decodes the first Apple Lossless track of an MP4 or M4A file: mono or stereo,
16, 20, 24 or 32 bits. The first edit of the edit list trims it, except by less
than one movie tick. *(ADR 1695)*

## Devices

**std.audio.9** — `use std.audio.device` plays and records through a host
program that owns the platform's audio API, as `std.app` does (ADR 0838), so no
AIL code runs on an audio callback. `open() proc.Child ! DeviceError` (or `open_at(cmd)` with a given program) starts the
host (`AIL_AUDIO_HOST`, else the one built under `AIL_ROOT` by
`tools/audio-host/macos/run.sh`, `tools/audio-host/linux/run.sh` or
`tools/audio-host/windows/run.ps1`) and waits for its `ready` line;
`play(mut d, clip)` blocks until the clip has played; `close(move d)` stops the
host. `DeviceError` has `kind` (`enum DeviceKind`: `NoHost`, `Start`, `Version`,
`HostExited`, `Device`, `Protocol`, `NotAllowed` (`std.audio.15`), ADR 1068) and `message`, which is also its
display text. The host speaks one text line per message:
`play RATE CH BASE64`, `rec MS RATE CH`, then `done`, `data RATE CH BASE64` or
`error TEXT`. Built: macOS (AVAudioEngine on CoreAudio), Linux (ALSA, `tools/audio-host/linux/host.c`; `AIL_ALSA_DEVICE` picks the device) and Windows (WASAPI in shared mode, with the engine's sample-rate and channel conversion, so any clip format plays). A macOS host in AIL (`tools/audio-host/macos/ail`, Audio Queues) speaks the same lines and is not yet the default (ADR 1711). Where no host is built `open` fails with kind `NoHost`
and a message naming this rule; it never crashes.

**std.audio.10** — `record(mut d, ms, rate, channels) Clip ! DeviceError` records
from the default input. The clip has the rate and channels the device gave,
which may differ from those asked for; `resample` and `to_mono` adapt it.

**std.audio.12** — Streaming output, for video and games. `stream_open(mut d, rate,
channels)` opens one continuous output on the host; `stream_write(mut d, clip)`
queues a chunk (the clip must have the stream's rate and channels; about 20 ms
is a good size) and returns at once with a `StreamStatus`; `stream_status`,
`stream_pause`, `stream_resume` and `stream_flush` do what they say and return
the `StreamStatus` too; `stream_close` returns nothing. `StreamStatus` has `played`, the frames that have been heard, and
`buffered`, the frames queued and not yet played: `played` is the clock to
time video frames to, accurate to one chunk. `stream_flush` drops the queue and
zeroes both counts, for a seek. `stream_write` does not wait for playback and
the host's queue has no limit, so the caller applies back-pressure: write while
`buffered` is under about 200 ms of frames and sleep otherwise. The host protocol adds `open_stream RATE CH`,
`write BASE64`, `clock`, `pause`, `resume`, `flush` and `close_stream`, each
answered by the status line (`std.audio.14`; `ok` for open and close). All three hosts
(macOS, Linux, Windows) implement it. A host started with `--null` (or with
`AIL_AUDIO_NULL=1`) streams to a silent device whose clock runs in real time
and stops while paused; `open_null()` starts it that way, so a test or a
machine with no sound card can still stream. *(ADR 0993)*

**std.audio.13** — `stream_write_f32(mut d, clip) StreamStatus ! DeviceError` is
`stream_write` with the samples sent as little-endian 32-bit floats (protocol
`writef BASE64`), so a host whose output is float (macOS) plays them without
rounding to 16 bits; a 16-bit output (the Linux and Windows streams) rounds and
clamps them. Everything else is `stream_write`'s. *(ADR 1620)*

**std.audio.14** — `StreamStatus` also has `routes`, how many times the output
device changed under the stream (headphones plugged in or out, Bluetooth
connected, the default output switched). On a change the host carries on on
the new output, drops what was queued and zeroes `played` and `buffered`, as
`stream_flush` does; a program that sees `routes` rise writes again from where
its own clock had got to. The status line is `played N buffered M routes R delay D` (`std.audio.41`).
On Linux ALSA's `default` follows the user's output itself, so `routes` rises there only when the device
went away and was opened again. When the output goes away and no other is there, the host keeps running:
`stream_write` fails with kind `Device` (`no device`), and a later write succeeds once an output is there.
*(ADR 1620)*

**std.audio.15** — Continuous input, for live meters and pitch: `input_open(mut d,
rate, channels) InputInfo ! DeviceError` starts recording from the default
input and gives `struct InputInfo { rate int, channels int, bluetooth bool,
name str }`: the rate and channels the device records at (near those asked
for), whether it is Bluetooth, and its name (`""` where the platform gives
none; Windows for now). `input_read(mut d) audio.Clip ! DeviceError` returns
at once with everything recorded since the last read, as 32-bit floats, so a
24-bit microphone keeps its bits; the clip is empty when nothing new arrived,
and its rate and channels are the device's (they change if the input does).
The host keeps at most 60 seconds unread and drops the oldest. `input_close(mut
d)` stops it; `input_read` after it fails with kind `Device`. The protocol adds
`open_input RATE CH` -> `input RATE CH BT NAME`, `read` -> `dataf RATE CH
[BASE64]` and `close_input` -> `ok`. On the silent device (`open_null`) the
input is silence, as many frames as real time has passed. *(ADR 1620)*
`input_open` and `record` fail with kind `NotAllowed` when the system doesn't let
the app use a microphone, and with kind `Device` when there is none; `message` says
which setting changes it. On macOS the first of them makes the system ask the person,
and returns when they have answered, or after 30 seconds with `NotAllowed`; a later call looks again. The answer
belongs to the app the program was started from: its bundle, which has to say why it
records (`microphone`, `mod.pkg.14`), or the terminal. On Windows the setting is the one
for desktop apps; Linux has none. The host's reply is `error input not allowed: TEXT`.
Every call returns. `input_open(mut d, rate, channels, wait_ms)` and `record(mut d, ms, rate,
channels, wait_ms)` give the host `wait_ms` milliseconds to answer (50000 when left out; `record`
adds `ms`), and the other calls 30 seconds (`play` adds the clip's length). A host that says
nothing for that long is stopped, so that a late answer isn't taken for the next one's: the error
has kind `HostExited`, as every later call on that host has, and `open` starts another. The
macOS hosts record in a process of their own, because a call into the system can wait without
end there: they answer `error` when the input hasn't started 10 seconds after it was allowed,
stop that process, and then take the next `open_input` as usual, with the output still playing.
A MacBook's own microphone is off while its lid is closed: opening it then fails at once with
kind `Device`, and `message` says so and names another connected input; none is chosen for the program.

**std.audio.41** — `StreamStatus` also has `delay`, the frames at the stream's rate
between the output taking a frame and it being heard: a few milliseconds for
built-in speakers, often over a hundred for Bluetooth headphones. It is already
counted: a frame on its way is in `buffered`, and `played` is what has been heard,
on every host. So time pictures to `played`, and use `delay` to know how soon a
change can be heard. It is the delay the system reports; a wireless output that
reports less is heard later than `played` says. The silent device's is 0, and
Linux gives the last one measured while playing. *(ADR 1670)*

**Planned (no rule ID yet):** a PipeWire host; mixing several
plays in a task off the audio thread.

## Sound toolkit

Signal processing for music software, written in AIL, every result checked
against NumPy and ffmpeg (see `tests/cases/std_audio_fft.ail` and the other
`std_audio_*` cases). Signals are `List[float]`, interleaved when they have
channels; every module is imported with `use`.

**std.audio.16** — `use std.audio.fft`: discrete Fourier transforms of any
length `n >= 1`, with NumPy's sign and scale (forward `sum x[j] e^(-2 pi i jk/n)`,
the inverse divided by `n`). A `Spectrum` holds `re` and `im`. `plan(n)` makes
a `Plan` once per length; `forward(p, mut s)` and `inverse(p, mut s)` transform in
place. Lengths whose prime factors are all 61 or less run a mixed-radix Stockham
transform; any other length runs Bluestein's algorithm on a power of two.

**std.audio.17** — `rfft(x, n) Spectrum` is NumPy's `rfft(x, n)`: `x` cut or
padded with zeros to `n`, `n / 2 + 1` bins. `irfft(s, n) List[float]` is NumPy's
`irfft(s, n)`: bins past `n / 2` are dropped, missing ones are zero, and the
imaginary parts of bin 0 and, for even `n`, bin `n / 2` are ignored.
`real_plan(n)` makes a `RealPlan` for many blocks of one size: `rfft_at(p, x, from)`
transforms the `n` samples from `x[from]` (zeros past the end) and
`irfft_with(p, s)` inverts. `rfftfreq(n, d)` is `k / (n d)` for each bin and
`magnitudes(s)` each bin's absolute value.

**std.audio.45** — A work area kept between real transforms. `work(p RealPlan) Work`
makes one for the plan's length: `re` and `im` hold the `n / 2 + 1` bins and
`samples` the `n` samples. `rfft_in(p, x, from, mut w)` leaves in `w.re` and `w.im`
the values `rfft_at(p, x, from)` returns, and `irfft_in(p, mut w)` leaves in
`w.samples` the values `irfft_with` returns for the bins in `w.re` and `w.im`,
which it does not change. Neither allocates. The lengths of the work area's lists
must be those `work(p)` gave them (a contract). A work area is a plain value: one
task uses it at a time, and each iteration of a `par for` makes its own.

**std.audio.18** — Short-time transforms. `hanning(n)` is NumPy's symmetric Hann
window and `hann(n)` the periodic one, `0.5 - 0.5 cos(2 pi k / n)`.
`stft(x, window, hop, pad) Stft` cuts frames as long as `window` every `hop`
samples, multiplies each by the window and transforms it; `pad` is `Pad.Off`
(frames straight from `x`, `1 + (len - n) / hop` of them; a shorter `x` is padded
with zeros to one frame), `Pad.Zeros` (`n / 2` zeros before and `n` after) or
`Pad.Reflect` (`n / 2` samples mirrored at each end, as PyTorch's
`stft(center=True)`). An `Stft` has `n`, `hop`, `frames`, `bins`, `pad` and `re`,
`im` frame-major: bin `k` of frame `f` is at `f * bins + k`. `stft_mag` is the same
with the magnitudes in `re` and `im` empty. `istft(s, window, length, floor: 1e-8)`
inverts: each frame's `irfft` times the window, added at its place, divided by
the sum of the squared windows there (at least `floor`), the padding removed,
`length` samples. Frames run on all cores; the result does not depend on how many.

**std.audio.19** — `use std.audio.limiter`: `limit(x, channels, rate, ceiling: 0.94,
lookahead_ms: 5.0, release_ms: 80.0)` holds every frame's peak at or under the
ceiling. Each frame needs gain `min(1, ceiling / peak)`; the gain is the least
need within the look-ahead either side (cut at the ends of `x`), smoothed by a
box average of the look-ahead's length that never rises above it, then
released toward 1 along `1 - (1 - g) e^(-32 / (release * rate))` every 32
frames, holding while the block's least gain is at or under the current one.
Frames whose gain is 1 are returned unchanged, bit for bit; when no sample is
over the ceiling the result is `x`. `limit_clip(c, ...)` limits a `Clip`.

**std.audio.20** — `use std.audio.loudness`: `lufs(c) float` is the integrated
loudness of ITU-R BS.1770-4 and EBU R128: K-weighting, the mean square of 400 ms
blocks every 100 ms, channel weights 1 (and 1.41 for channels 3 and 4 of five,
or 4 and 5 of six, where channel 3 is the LFE and left out), the absolute gate at
-70 LUFS and the relative gate 10 LU under the mean of the blocks that pass it.
A clip shorter than a block, or under the gate everywhere, is `-70.0`.
`true_peak(c)` is the largest absolute value of each channel oversampled 4x
(2x from 96 kHz, none from 192 kHz) by a 129-tap Kaiser-windowed sinc, and never
less than the sample peak; `true_peak_db(c)` is `20 log10` of it, minus infinity
for silence. `rms_db(x)` is `20 log10(rms + 1e-9)`.

**std.audio.21** — `use std.audio.resampler`: `to_rate(c, rate) Clip` resamples by
a Kaiser-windowed sinc (32 zero crossings a side at the lower rate, beta 9) that
cuts at 97% of the lower Nyquist frequency; the result has
`ceil(frames * rate / c.rate)` frames and its sample 0 is at the same instant.
`frac(c, rate) Clip` is PyTorch julius's `resample_frac`: a Hann-windowed sinc
(24 zero crossings a side) cutting at 94.5% of the lower Nyquist frequency, each
phase normalised to sum 1, the edge frames repeated outward; the result has
`floor(frames * rate / c.rate)` frames.
`stretch(x, channels, ratio)` is NumPy's
`interp(linspace(0, n - 1, m), arange(n), x)` per channel, with
`m = round(n / ratio)` (halves to even, at least 1); `linear(x, m)` the same for a
mono `x` and a given `m`.

**std.audio.22** — `use std.audio.pitch`: `yin(x, channels, rate, hop_s: 0.01,
fmin: 70.0, fmax: 900.0) List[float]` is the pitch in Hz every `hop_s` seconds, 0.0
where unvoiced: the channels averaged, resampled by `resampler.linear` to 16 kHz,
1024-sample windows; a window whose RMS is at most `max(1e-4, 0.15 *` the 60th
percentile of the windows' RMS`)` is unvoiced; otherwise the first lag in
`16000 / fmax .. 16000 / fmin` where the cumulative-mean-normalised difference
dips under 0.15, followed to the bottom of the dip and refined by a parabola, is
the period. The list has one value more than there are whole windows (the last
is 0.0). `shift(x, channels, rate, semitones)` keeps the length: `stretch` by
`2^(semitones / 12)`, then 40 ms Hann windows every 20 ms overlap-added back,
each read from its place scaled to the stretched length, divided by the sum of
the windows (at least 1e-3).

## Network layers

The 1-D layers of audio networks (the Oobleck VAE of the music model, DAC,
BigVGAN, Demucs), written in AIL over time-major rows of `f32`: row `t` of a
signal with `c` channels is `x[t * c..(t + 1) * c]`. Each conv is one product of
`scores32_f32` (type.bytes.77): the weights are the heads and the keys are input
rows side by side, read in place.

**std.audio.30** — `use std.audio.conv`. `snake(alpha, beta, log_scale)` is the
snake activation `x + ib * sin(a x)^2` per channel, with `a = exp(alpha)` and
`ib = 1 / (exp(beta) + 1e-9)` when `log_scale`, else `a = alpha` and
`ib = 1 / (beta + 1e-9)`. `Snake.apply(x)` computes each value in `float` and
rounds it to `f32`; `sin2(x)` is the `sin(x)^2` it uses, within 2e-9 of the exact
value (x less the nearest multiple of pi, then the Taylor sine to degree 13).

**std.audio.31** — `conv1d(weight, bias, ic, oc, k, stride, pad, dil)` makes a
`Conv1d` from PyTorch's `[oc, ic, k]` weight layout and `oc` biases (or none);
sizes that do not fit fail with `ConvError`. `out_len(nt)` is
`(nt + 2 pad - dil (k - 1) - 1) / stride + 1` (at least 0). `run(x, nt)` is
PyTorch's `conv1d` over `nt` rows of `ic` channels, zeros outside the rows: each
output is a sum of f32 products of the weights and inputs rounded to `f32`
(the order of the sum is not specified), plus the bias, rounded to `f32`.
`run_snake(x, nt, s)` applies the snake `s` to each input value first (no snake
when `s` has no channels). `weight_norm(g, v, rows)` is PyTorch's weight norm
over dimension 0 in `float`: row `i` of `v` scaled to length `g[i]`.

**std.audio.32** — `conv_transpose1d(weight, bias, ic, oc, k, stride, pad)` makes
a `ConvT1d` from PyTorch's `[ic, oc, k]` layout (no output padding, no
dilation). `out_len(nt)` is `(nt - 1) stride - 2 pad + k`; `run` and
`run_snake` are PyTorch's `conv_transpose1d` with the sums and roundings of
std.audio.31. Inside, output `o` is phase `(o + pad) % stride` of input row
`(o + pad) / stride`, so the layer is `stride` plain convs of `ceil(k / stride)` taps.

**std.audio.35** — `use std.audio.pitch`: `dio(x, channels, rate, f0_floor: 71.0,
f0_ceil: 800.0, frame_ms: 5.0) Track` is WORLD's DIO pitch tracker with WORLD's defaults
(two bands per octave, no downsampling, allowed range 0.1): the channels averaged, the DC
removed and a 50 Hz low cut applied; in each band (boundaries `f0_floor * 2^(k/2)`) the
signal low-passed by a Nuttall window, the intervals between its rising and falling
zero crossings, peaks and dips interpolated to the frame times, their mean the band's
candidate and their spread its score; per frame the best-scored candidate, then WORLD's
four clean-up passes. `Track` holds `f0` (Hz, 0.0 where unvoiced) and `times` (s), one
frame every `frame_ms`, `1000 * frames / rate / frame_ms + 1` of them. The results equal
WORLD's to rounding, except that a frame inside a stretch of one repeated value (digital
silence) longer than the filters is always unvoiced, where WORLD's answer there rests on
its transform's rounding. The bands are filtered in blocks, so memory grows with the
length of the track and its zero crossings, not with a transform of the whole song per
band. *(ADR 1641)*

**std.audio.36** — `stonemask(x, channels, rate, t Track) List[float]` refines each
frame of `t` by WORLD's StoneMask: the instantaneous frequency of the first 2, then 6,
harmonics in a Blackman window three periods long, weighted by their amplitudes; a frame
whose F0 is at most 40 Hz or above `rate / 12` gives 0.0, and a correction of more than
20% keeps the frame's F0 from `t`. *(ADR 1641)*

**std.audio.39** — `stretch(x, channels, rate, frames) List[float]` makes `x` exactly
`frames` frames long with its pitch kept (WSOLA): Hann windows of `round(rate / 20)`
frames (made even) every half window on the output, each read from within a quarter
window of its place scaled by `n / frames`, at the start whose channel mean has the
highest correlation (every second sample, over the root of the candidate's energy) with
the input just after the previous window's start plus half a window; the sum is divided
by the sum of the windows (0 where under 1e-4). Fewer frames than a window, or a ratio
within 1e-6 of 1, are linearly interpolated (`stretch` of std.audio.21 to `frames`).
*(ADR 1647)*

**std.audio.40** — `retune(x, channels, rate, t Track, semitones List[float])
List[float]` moves the pitch of `x` (interleaved) by `semitones`, one value per frame of
`t` (frames past the end count as 0), with the formants kept and the length unchanged:
pitch-synchronous overlap-add. Pitch marks fall on the channels' mean low-passed by two
1 ms boxes: in a voiced stretch of `t` one per period at its highest point, found within a
quarter period of where the last mark and the period put it; elsewhere one every 5 ms.
Output marks start at the first input mark; each follows the last by the input marks'
spacing there divided by `2^(semitones / 12)` (by the spacing alone at an unvoiced mark)
and takes the grain of the nearest input mark, a Hann window reaching the larger spacing
on either side of it. The output is the grains' sum divided by the windows' sum (the input
where that is under 1e-3), so a map of zeros gives `x` back exactly. Meant for one voice.
*(ADR 1648)*

**std.audio.33** — `use std.audio.mel`: mel scales and filter banks, as librosa.
`hz_to_mel(f, htk: false)` is the Slaney scale (`3f / 200` under 1 kHz, `15 +
ln(f / 1000) / (ln 6.4 / 27)` above), or with `htk` `2595 log10(1 + f / 700)`;
`mel_to_hz` inverts it. `filters(rate, n_fft, n_mels, fmin: 0.0, fmax: 0.0, htk: false,
slaney: true) List[float]` is librosa's `filters.mel` in double precision, row-major
`[mel][bin]` over the `n_fft / 2 + 1` bins: `n_mels + 2` edges evenly spaced in mels
from `fmin` to `fmax` (0.0 or less: `rate / 2`), triangle `i` rising from edge `i` to
`i + 1` and falling to `i + 2`, scaled by `2 / (edge i+2 - edge i)` (hertz) with
`slaney`. `spectrogram(s Stft, bank, n_mels, power: 2.0)` is frame-major `[frame][mel]`:
each mel the dot of its bank row with the frame's bins raised to `power` (`re^2 +
im^2` at 2.0, the magnitude at 1.0; an `stft_mag` input only with 1.0). Frames run
on all cores; the result does not depend on how many.

**std.audio.34** — `use std.audio.align`: `dtw(cost, n, m, single: false)` is the
cheapest monotone path through an `n` by `m` row-major cost matrix from (0, 0) to
(n - 1, m - 1), each step one row, one column or both: the path's row indices and
column indices in order. Running costs start at 0.0 in the corner and infinity on
the edges; a cell takes the least of its three predecessors, ties to the diagonal,
then the row step, then the column step, and the trace back from the far corner
follows the column edge to the start: openai-whisper's `dtw_cpu`. With `single`
each running cost is rounded to `f32`. `median_filter(x, rows, width)` replaces each
of a row's numbers by the median of the `width` (odd) numbers centred on it, the row
reflected at its ends without repeating the edge; a row of at most `width / 2`
numbers is unchanged.

## Rejected alternatives

- **YIN alone for singing (std.audio.35)**: `yin` (std.audio.22) is the music app's quick
  tracker; its auto-tune and voice tools use WORLD's DIO + StoneMask, whose voicing and
  pitch differ from YIN's. A port of WORLD keeps those results identical.
- **Rubber Band or a phase vocoder for `retune` (std.audio.40)**: the music app ran
  Rubber Band's R3 engine for auto-tune. A phase vocoder smears transients and needs a
  separate formant step; PSOLA keeps each cycle's shape (so the formants) by construction,
  leaves unshifted audio untouched, and on the app's vocal stem tuned closer and kept the
  spectral envelope closer than Rubber Band at a quarter of the time.
- **A phase vocoder for `stretch` (std.audio.39)**: smears transients and makes voices
  phasey at the small ratios word edits use; WSOLA keeps each window's own waveform (ADR 1647).
- **`resampler.stretch` for word edits**: changes the pitch with the length (ADR 1647).
- **WORLD's Harvest**: more robust on breathy voices but about ten times slower; nothing
  needs it yet.

- Callbacks from the audio thread into AIL: break `ffi.decl.3` and risk GC pauses in real time.
- Linking SDL, miniaudio or PortAudio: custom tooling by default (ADR 0009).
- Integer sample clips: float keeps mixing and DSP simple; WAV encode converts.
- Toolkit in single precision: the music app's NumPy code mixes float32 and
  float64; `float` everywhere matches the float64 results and is never less exact.
- A per-call FFT with no plan: the STFT and pitch tracker transform thousands of
  blocks of one size, and a plan makes the twiddles once.
- Linking FFTW, libsamplerate or libebur128: custom tooling by default (ADR 0009).
- A `WavFormat` struct with free bit depth and tag: four kinds cover every file the app and the stores use (ADR 1623).
- libFLAC's Tukey(0.5) window for FLAC LPC: 3 to 10% larger files than Welch on lowpassed music (ADR 1623).
- Planning all four stereo modes per frame: 0.2% smaller, twice the work (ADR 1623).
- Layers on `Tensor[f32]` with im2col and `matmul`: the copy of every window costs
  `k` times the input and `matmul` reaches about half the dot-product kernel's speed;
  keys read in place need no copy.
- Half-precision im2col (ggml's conv): about 25 dB on the music VAE's encoder
  against single precision; std.audio.conv stays above 100 dB.
- An MP3 encoder by porting LAME: LGPL, not Apache-compatible (ADR 1628).
- A LAME tag naming LAME or Lavc so FFmpeg trims the delay: it would claim another encoder made the file (ADR 1628).
- Stopping the MP3 outer loop once every band is under its allowed noise: 1 to 4 dB worse noise-to-mask than lowering the worst band further (ADR 1628).

## Examples

```ail rules=std.audio.1,std.audio.2,std.audio.3,std.audio.4,std.audio.5,std.audio.6,std.audio.7
use std.audio

fn main() !
    t := audio.tone(440.0, 100, 8000, 0.5)
    print(audio.frames(t))
    print(audio.duration_ms(t))
    print(audio.peak(t) > 0.49 and audio.peak(t) <= 0.5)
    s := audio.silence(8000, 1, 50)
    print(audio.frames(s))
    m := audio.mix(t, s)?
    print(audio.frames(m))
    print(audio.frames(audio.concat(t, s)?))
    print(audio.frames(audio.resample(t, 16000)))
    st := audio.Clip(rate: 8000, channels: 2, samples: [0.5, -0.5, 1.0, 0.0])
    print(audio.to_mono(st).samples)
    w := audio.encode_wav(t)
    print(w.len())
    back := audio.decode_wav(w)?
    print(back.rate)
    print(back.channels)
    print(audio.frames(back))
    d := audio.peak(back) - audio.peak(t)
    print(d < 0.001 and d > -0.001)
    bad := audio.decode_wav(b"nope") else err
        print("error: {err}")
        t
    print(audio.frames(bad))
    odd := audio.concat(t, st) else err
        print("error: {err}")
        t
    print(audio.frames(odd))
```

```ail norun rules=std.audio.8,std.audio.9,std.audio.10
use std.audio
use std.audio.device

fn main() !
    mut d := device.open()?
    device.play(mut d, audio.tone(440.0, 500, 44100, 0.3))?
    heard := device.record(mut d, 1000, 44100, 1)?
    print(audio.peak(heard))
    pcm := audio.to_pcm16(heard)
    print(audio.frames(audio.from_pcm16(pcm, heard.rate, heard.channels)) == audio.frames(heard))
    device.close(move d)
```

```ail rules=std.audio.8,std.audio.9
use std.audio
use std.audio.device

fn main() !
    t := audio.tone(440.0, 20, 8000, 0.5)
    print(audio.to_pcm16(t).len())
    c := device.open_at("/nonexistent/ail-audio-host") else err
        print(err.kind)
        return
    device.close(move c)
```

```ail rules=std.audio.11
use std.audio

fn main() !
    c := audio.decode_flac(b"RIFF") else err
        print("error: {err}")
        return
    print(audio.frames(c))
```

```ail rules=std.audio.7,std.audio.23,std.audio.24
use std.audio
use std.audio.wav

fn main() !
    t := audio.tone(440.0, 10, 48000, 0.5)
    b := wav.encode(t, wav.Kind.Int24)
    print(b.len())
    back := audio.decode_wav(b)?
    print(audio.frames(back) == audio.frames(t))
    print(wav.encode16_dither(t, 1) == wav.encode16_dither(t, 1))
```

```ail rules=std.audio.25,std.audio.26
use std.audio
use std.audio.flac

fn main() !
    t := audio.tone(440.0, 100, 44100, 0.5)
    f := flac.encode(t, 16)?
    print(f.len() < audio.frames(t) * 2)
    back := audio.decode_flac(f)?
    print(audio.frames(back))
    bad := flac.encode(t, 32) else err
        print("error: {err}")
        return
    print(bad.len())
```

```ail rules=std.audio.27,std.audio.28,std.audio.35
use std.audio
use std.audio.mp3

fn main() !
    t := audio.tone(440.0, 500, 44100, 0.5)
    f := mp3.encode(t, 192)?
    print(f[0..3].text())
    print(f.len() < audio.frames(t) * 2)
    bad := mp3.encode(t, 100) else err
        print("error: {err}")
        return
    print(bad.len())
```

```ail rules=std.audio.37
use std.audio
use std.audio.mp3

fn main() !
    t := audio.tone(440.0, 500, 44100, 0.5)
    back := mp3.decode(mp3.encode(t, 192)?)?
    print("{back.rate} {back.channels} {audio.frames(back)}")
    bad := mp3.decode(b"not audio") else err
        print("error: {err}")
        return
    print(bad.rate)
```

```ail rules=std.audio.38
use std.audio
use std.audio.aac
use std.audio.tags
use std.media.mp4

fn main() !
    tone := audio.tone(440.0, 500, 44100, 0.5)
    mut e := aac.encoder(44100, 1, 96000)
    mut w := mp4.writer(16, 16, 30)
    w.set_audio(44100, 1, 96000)
    w.audio_delay = e.delay()
    w.audio_length = tone.samples.len()
    for au in e.encode(tone.samples)
        w.add_audio(au)
    for au in e.flush()
        w.add_audio(au)
    file := bytes.from_list(w.finish())
    m := mp4.read(file)?
    print("{m.tracks[0].codec} {m.tracks[0].rate} {m.tracks[0].channels}")
    c := aac.decode_m4a(file)?
    print("{c.rate} {c.channels}")
    print(tags.read(file).title.len())
    r := aac.decode_adts(b"") else err
        print("error: {err}")
        return
    print(r.rate)
```

```ail rules=std.audio.42,std.audio.43,std.audio.44
use std.audio
use std.audio.aiff
use std.audio.alac
use std.audio.ogg

fn main()
    form := b"FORM\x00\x00\x00\x32AIFFCOMM\x00\x00\x00\x12\x00\x01\x00\x00\x00\x02\x00\x10"
    rate := b"\x40\x0e\xac\x44\x00\x00\x00\x00\x00\x00"
    sound := b"SSND\x00\x00\x00\x0c\x00\x00\x00\x00\x00\x00\x00\x00\x40\x00\xe0\x00"
    print(aiff.decode(form + rate + sound) else audio.silence(1, 1, 0))
    print(ogg.comments(b"").len())
    lost := ogg.decode(b"not a song") else err
        print("error: {err}")
        c := alac.decode_m4a(b"") else err2
            print("error: {err2}")
            return
        print(c.rate)
        return
    print(lost.rate)
```

```ail norun rules=std.audio.12
use std.audio
use std.audio.device

fn main() !
    mut d := device.open()?
    device.stream_open(mut d, 8000, 1)?
    chunk := audio.tone(440.0, 20, 8000, 0.3)
    for _ in 0..25
        st := device.stream_write(mut d, chunk)?
        if st.buffered > 800
            print("{st.played} frames played, {st.buffered} queued")
    after := device.stream_flush(mut d)?
    print("{after.played} played after the flush")
    device.stream_close(mut d)?
    device.close(move d)
```

```ail rules=std.audio.12
use std.audio
use std.audio.device

fn main() !
    c := device.open_at("/nonexistent/ail-audio-host") else err
        print("no audio device: {err.kind}")
        return
    device.close(move c)
```

```ail norun rules=std.audio.13,std.audio.14,std.audio.15
use std.audio
use std.audio.device

fn main() !
    mut d := device.open()?
    device.stream_open(mut d, 48000, 2)?
    st := device.stream_write_f32(mut d, audio.tone(440.0, 20, 48000, 0.3))?
    print("{st.played} played, {st.routes} output changes")
    device.stream_close(mut d)?
    mic := device.input_open(mut d, 48000, 1)?
    print("recording from {mic.name} at {mic.rate} Hz")
    heard := device.input_read(mut d)?
    print(audio.peak(heard))
    device.input_close(mut d)?
    device.close(move d)
```

```ail rules=std.audio.13,std.audio.14,std.audio.15,std.audio.41
use std.audio.device

fn main() !
    st := device.StreamStatus(played: 960, buffered: 4800)
    print("{st.routes} {st.delay}")          # 0 0: no output change, no delay known
    mic := device.InputInfo(rate: 48000, channels: 1, bluetooth: false, name: "MacBook Air Microphone")
    print("{mic.name} at {mic.rate} Hz")
    c := device.open_at("/nonexistent/ail-audio-host") else err
        print("no audio device: {err.kind}")
        return
    device.close(move c)
```

```ail rules=std.audio.45
use std.audio.fft
fn main()
    x := [(k % 7).to_float() for k in 0..64]
    p := fft.real_plan(16)
    mut w := fft.work(p)                                 # made once, used for every block
    mut same := true
    for from in [0, 16, 32, 48]
        fft.rfft_in(p, x, from, mut w)
        if w.re != fft.rfft_at(p, x, from).re
            same = false
        for k in 0..w.re.len()                           # a filter changes the bins in place
            w.re[k] = w.re[k] * 0.5
            w.im[k] = w.im[k] * 0.5
        fft.irfft_in(p, mut w)
        if (w.samples[3] - 0.5 * x[from + 3]).abs() > 0.000000001
            same = false
    print(same)                                          # true
```

```ail rules=std.audio.16,std.audio.17,std.audio.18,std.audio.19,std.audio.20,std.audio.21,std.audio.22
use std.audio.fft
use std.audio.limiter
use std.audio.loudness
use std.audio.pitch
use std.audio.resampler
fn main()
    t := audio.tone(441.0, 1000, 44100, 0.5)
    s := fft.rfft(t.samples, 4410)
    mags := fft.magnitudes(s)
    print(mags.index_of(mags.max() else 0.0))            # 44: 441 Hz in 10 Hz bins
    back := fft.irfft(s, 4410)
    print((back[100] - t.samples[100]).abs() < 0.000000001)
    st := fft.stft(t.samples, fft.hanning(2048), 512, fft.Pad.Zeros)
    print("{st.frames} frames of {st.bins} bins")
    y := fft.istft(st, fft.hanning(2048), 44100)
    print((y[5000] - t.samples[5000]).abs() < 0.000000001)
    loud := audio.gain(t, 2.0)
    held := limiter.limit_clip(loud)
    print(audio.peak(held) <= 0.94 + 0.000000001)
    print("{loudness.lufs(t):.1} LUFS")
    print(resampler.stretch([0.0, 1.0, 2.0, 3.0], 1, 2.0))
    down := resampler.to_rate(t, 22050)
    print(audio.frames(down))
    f0 := pitch.yin(t.samples, 1, 44100)
    print("{f0[50]:.0} Hz")
```

```ail rules=std.audio.30,std.audio.31,std.audio.32
use std.audio.conv
fn main() !
    s := conv.snake([0.0, 0.0], [0.0, 0.0], true)
    print(s.apply([0.5.to_f32(), 1.0.to_f32()]))    # x + sin(x)^2
    w := conv.weight_norm([1.0, 1.0], [3.0, 4.0, 0.0, 2.0], 2)
    c := conv.conv1d(w, [0.0], 2, 1, 2, 1, 0, 1)? "weights"
    x := [1.0.to_f32(), 0.0.to_f32(), 0.0.to_f32(), 1.0.to_f32()]
    print(c.run(x, 2)? "input")                       # [1.6]: 0.6 * 1 + 1 * 1
    up := conv.conv_transpose1d([1.0, 2.0], [], 1, 1, 2, 2, 0)? "weights"
    print(up.run([1.0.to_f32(), 3.0.to_f32()], 2)? "input")   # [1.0, 2.0, 3.0, 6.0]
```

## Open

Vorbis and MP3 decoders (FLAC is done, ADR 0974); MPEG-2 (22.05 kHz and below) and variable bit rate MP3; spatial audio; f32 sample storage for tokens and speed
once `List[f32]` is native-fast.
