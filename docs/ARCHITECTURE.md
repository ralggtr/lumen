# Architecture — Cycle 01

See [ROADMAP.md](ROADMAP.md) for milestone sequencing and proposed future amplifier routing. The graph below describes the current implementation.

The engine owns one independent mono NAM instance and optional mono cabinet convolution. Input trim precedes NAM; output trim follows cabinet. The resulting mono signal is duplicated to stereo. This is dual mono, not spatial stereo. True bypass routes sanitized mono input to both outputs at unity, ignoring both trims; transitions crossfade for 10 ms while inference/convolution continue running to retain state.

```mermaid
flowchart LR
  Input[Mono input] --> Trim[Smoothed input drive]
  Trim --> NAM[NAM DSP]
  NAM --> Cab[Optional cabinet]
  Cab --> Volume[Smoothed listening output]
  Volume --> Mix[Bypass crossfade]
  Input --> Mix
  Mix --> Stereo[Left and right]
```

`Engine(Config)` prepares a graph, `process` advances it, `reset` restores initial recurrent state by recreating the model, and `release` releases processing resources. Construction/reset/release/destruction are non-real-time operations. Reset reconstructs rather than assuming NAM Reset clears every architecture's recurrent history. Preparation is transactional: a failed replacement never destroys the currently installed graph.

The portable engine uses standard C++, NAM and Eigen. It contains no JUCE classes, file-format adapters, UI, audio devices, JavaScript or DAW API. NAM model file parsing lives in `engine/neural` outside processing; WAV reading and offline IR conversion live in `adapters/juce`. The CLI and application invoke the same graph. The application currently coordinates the device and presentation in one small native component; extracting a device service is appropriate before another frontend is implemented.

## State and lifetimes

| State | Owner / update rule |
|---|---|
| NAM recurrence, convolution history, ramps, buffers | One processing thread per engine |
| Engine Config | Immutable after preparation; graph constructor copies it |
| User-editable trims/bypass/input selection | Message-thread UI, independent lock-free scalar atomics read by audio |
| Prepared graph | Worker owns it until future completion; message thread installs after callback removal |
| Retired graph | Destroyed on message thread after in-flight callback has finished |
| Meters | Audio writes atomic scalar snapshots; 15 Hz UI reads |
| Presentation and errors | Message thread only; callback publishes boolean fault flags |
| Persisted configuration | Not implemented; each launch starts muted with no model |

One background job is allowed at a time. File parsing, IR conversion and model warm-up occur in that job. A completed candidate is rejected if the device rate changed during preparation. JUCE callback removal establishes quiescence before replacement; reattachment starts a 10 ms monitoring fade. Shutdown stops callbacks before destroying the engine; a running preparation job owns its own copies and is joined outside audio processing.

The UI has separate physical-channel enable controls in the JUCE selector and first/second-enabled-input guitar selection. Output selection uses JUCE stereo pairs. Zero selected inputs or fewer than two active outputs yields silence. Device stop/errors disable monitoring. Rate changes mute incompatible engines until a valid replacement is ready. A failed same-rate load retains the current engine; a failed changed-rate load leaves it retained but muted.

## Limits and architectural concerns

The reference PDFs and schematic remain absent; no architectural or schematic conclusions can be attributed to them. The owner supplied the original graphical mockup on 2026-12-30 (references/design/lumen-reference.png). The native editor now follows its textured rack panels, chrome borders, silver controls, mint accents and amber readouts. Functional M1 sections are Neural Amplifier, Cabinet Studio, and Audio & Output. Audio device configuration opens in a separate owned window. No programmable preamp, power amp, preset or effects controls are simulated.

Skin.h contains presentation-only look-and-feel drawing, a cached procedural tolex texture and segmented meters. Main maps a 1280×800 logical layout into a resizable window; JUCE handles high-DPI rendering and transformed hit testing. Meter decay is presentation-only. The skin outlives its controls, and the settings window closes before the device manager is destroyed. The original mockup is a design reference, not a bitmap UI overlay or a runtime dependency.

Known upstream blocking locks in JUCE AudioDeviceManager/CoreAudio mean the complete device path does not yet satisfy the strict no-blocking acceptance gate. Our process callback and shared engine add no locks. Resolving that boundary is an M1 task, not grounds to claim acceptance or silently fork a device backend. See REALTIME_CONSTRAINTS.

Streaming sample-rate conversion around NAM is deferred. Mismatches and missing training rates fail explicitly. Offline IR conversion uses a windowed-sinc anti-alias filter with tap-density compensation and no peak normalization. Native-rate IRs are preferred for reference comparisons. Cabinet uses NAM's zero-additional-latency hybrid direct/partitioned FFT Linear implementation; IR-intrinsic delay and hardware buffering are not engine algorithmic latency.

No new abstraction is created for speculative preamp, power amp, MIDI, plugin hosting or embedded targets. Future frontend/host adapters can translate stable parameters and resource requests without changing the processing graph.
