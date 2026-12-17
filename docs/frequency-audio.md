# Frequency audio

The Frequency preset draws eight bars, and the Oscillo preset a waveform trace, from the real audio of one OBS source that you choose. They are the only presets that use audio. This page explains what they measure, what Tonearm does with the audio, and what it never does.

## Choosing a source

Pick the source that carries your music, for example an **Application Audio Capture** of your music player. The default is **None**, and with no source the bars stay at rest; Tonearm never picks a source for you and never creates one.

A source that mixes several things moves the bars for all of them. **Desktop Audio** also carries game sound, alerts and notification sounds; a microphone carries your voice. If the bars should follow only the music, give the music its own source.

## What the bars measure

- The audio is read **before the source's volume fader** in the OBS mixer. Turning the fader down does not make the bars smaller, and the bars move even when the source is not sent to your stream or recording. Muting the source in OBS does make the bars rest.
- The channels are mixed down to mono. Every 20 ms (50 times a second) the latest 2048 samples (about 43 ms at 48 kHz) go through a windowed FFT, and the energy is grouped into eight bands spaced evenly in pitch from 40 Hz to 16 kHz.
- Higher bands get a small boost so that ordinary music, which has most of its energy in the bass, fills the meter evenly. **Sensitivity** shifts the whole range up or down.
- When no audio has arrived for 0.3 seconds, the bars settle to rest instead of freezing.
- With **Reduce motion** on, the bars are always heavily smoothed and peak markers are hidden.

## What Oscillo draws

- Oscillo uses the same audio, read the same way. Instead of bands, it draws a 1024-sample window of the waveform as 192 columns in a small scope, locked to a zero crossing so the trace doesn't jitter.
- The trace is updated 30 times a second, or 12 times a second with **Reduce motion** on. With no source, a muted source or silence it rests as a flat line.
- **Sensitivity** sets the trace's height. Smoothing and Peak markers apply to Frequency only.
- The spectrum is computed only when a Frequency overlay listens to the source, and the waveform only when an Oscillo overlay does.

## Privacy

- Audio is analyzed in memory into eight numbers (Frequency) or a short waveform (Oscillo) and then discarded. It is never recorded, written to disk, logged or sent anywhere, and Tonearm makes no network requests for this feature.
- Tonearm listens only while a Frequency or Oscillo overlay is on screen in OBS (with a two-second grace period so a quick scene switch doesn't restart it). When no such overlay needs a source, Tonearm stops listening to it entirely.
- Tonearm never changes routing, volume, mute, monitoring, audio track assignments or any other setting of the source.
- The chosen source is stored in your scene collection by its OBS identifier. It is not included in exported preset files, because a source in one OBS setup doesn't exist in another.

## How it works

For contributors, the code is in `src/obs/audio-tap.cpp`, `src/core/spectrum.cpp` and `src/core/waveform.cpp`.

- Tonearm registers with `obs_source_add_audio_capture_callback`. The callback runs on OBS's audio thread and does a bounded amount of work: it mixes the block into a fixed-size lock-free ring buffer and records the time. It takes no locks, allocates nothing, logs nothing and never waits.
- One worker thread reads the ring at 50 Hz and runs the analysis. Several Frequency or Oscillo overlays that listen to the same source share one callback and one analysis. The worker exists only while at least one source is being listened to.
- When a source is removed, the worker notices, detaches the callback (OBS guarantees no callback is still running once removal returns) and releases its reference outside Tonearm's own lock. A missing source is looked up again every two seconds, so undoing a deletion reconnects it.
- Bar ballistics (rise, fall and peak hold) run on the render clock, so the motion is smooth at any frame rate regardless of when analysis results arrive.
