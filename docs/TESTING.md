# Validation and musical acceptance

## Automated checks

`ctest --preset release` runs the engine suite and, when `LUMEN_TEST_MODELS` is set, reference and allocator tests for each local model. Assertions use explicit exceptions/checks and remain active in Release.

The unit matrix covers 44.1/48/96 kHz × 32/64/128/256/512 frames, gain conversion, exact steady bypass, 10 ms bypass transition, independent engines, reset, reset-after-release reuse, released/no-model silence, non-finite input, missing/malformed models, wrong rates/unknown rates, short/invalid weight vectors, invalid dimensions, missing/invalid WAV, zero/odd/variable/oversized blocks, direct and 4,096-tap partitioned convolution, IR rate conversion length and interior impulse integral. Recurrent fixture tests use deliberately synthetic small NAM LSTM weights: these are test data, never advertised as an amplifier.

`lumen-reference model.nam` compares the graph with the pinned official NAM C++ API over 75,066 deterministic excitation samples with identical rate, gains, Reset/prewarm and variable blocks. Added latency is zero in this path; no arbitrary correlation shift is used to hide differences. Maximum absolute error must be ≤1e-6; RMS and relative RMS are reported. Both upstream examples produced zero residual in Cycle 01. This verifies adapter equivalence, not independent correctness of NAM itself or a trainer/Python reference.

`lumen-realtime-test model.nam` instruments allocations/deallocations around processing, including FFT cabinet and parameter changes. Its own deliberate allocation first verifies instrumentation. It does not cover JUCE device callbacks or all possible allocator entrypoints.

`python3 tools/offline-renderer/smoke.py --renderer build/release/lumen-render --model local/models/upstream-lstm.nam` generates a one-second nonmusical excitation and a 44.1 kHz IR in a temporary directory. It checks actual WAV rendering, IEEE float stereo/finite outputs, block equivalence, IR resampling, classification rejection and rate-mismatch errors. Temporary files are cleaned up. No copyrighted recording or generated music is needed.

Sanitizers: see BUILD. UBSan-only tests pass; ASan cannot initialize on the observed OS/CLT combination (also reproduced with an empty program), so address-safety validation remains pending. Release timing must never be taken from an instrumented build. Outstanding automated coverage includes complete device callback contention, thread sanitizer, device reconnection/rate changes, GUI failure preservation, malformed-file fuzzing and representative production-size model allocation/performance.

## Timing protocol

`lumen-bench model.nam 48000 64` warms 1,000 blocks then measures 20,000 blocks with steady-clock wall time. Reports mean, p99, p99.9, maximum, mean processing-period fraction, peak process RSS in native units (bytes on macOS, KiB on Linux), preparation duration and added algorithmic latency. This is engine-only; no cabinet is included in this command, no OS audio callback runs, and process RSS is not incremental model memory. A future full-device measurement must include adapter overhead, scheduler tails and representative IRs.

At 48 kHz/64 frames, period = 1,333.33 µs. This is neither analog round-trip latency nor a deadline guarantee. Use an interface loopback measurement for round-trip latency; document driver safety offsets, converters, buffer setting and physical path separately. Preserve headroom rather than optimizing solely to average CPU.

## First guitar sound

1. Use headphones/monitors connected to the intended interface. Turn listening volume down, disable unintended software/direct-monitor loops, and connect guitar to a Hi-Z input. Start LUMEN; monitoring is off and MASTER OUT defaults to -24 dB.
2. Click Enable audio input and grant macOS permission. If denied, enable LUMEN under System Settings → Privacy & Security → Microphone. Open AUDIO SETTINGS, choose the interface, and enable the guitar channel and a stereo output pair. Choose first/second enabled input as appropriate.
3. Select the model's actual sample rate (48 kHz for the local upstream examples). Start at 128/256 frames; later try 64. Load an authorized mono NAM model. Confirm its displayed name and ready status.
4. For an amplifier-only capture, select that classification and load an authorized mono IR; otherwise leave cabinet unloaded/bypassed. Do not assume `gear_type=amp` means cabinet-free.
5. Start with input drive at 0 dB and output at -24 dB. Enable Monitor and slowly raise listening level. Check input/output meters and avoid ADC clipping. **True bypass ignores both trims**, so lower the interface's physical listening level before comparing it.
6. Verify input and output trims have different roles, cabinet bypass works, global bypass passes dry signal, and a failed load retains the prior sound. Change rates only while monitoring is off; mismatched models are explicitly rejected.

## Thirty-minute acceptance record — PENDING

Record OS/build/model/IR hashes, provenance, interface/driver, sample rate, buffer size, input calibration, output level, CPU conditions and guitar/pickup details. Capture failure timestamps and steps; do not publish private recordings.

| Minutes | Exercise and pass criteria |
|---|---|
| 0–5 | Silence, sustained notes and decays; no unexplained noise, denormal stalls, clipping or stuck state |
| 5–15 | Guitar volume 10, 7, 4, 2; soft/aggressive picking, single notes, complex chords; dynamics remain natural |
| 15–20 | Legato, palm muting, long sustain and full decay; evaluate articulation, transient feel and cleanup honestly |
| 20–25 | Gain/bypass changes, cabinet load/bypass, valid/invalid NAM replacement; no crash, stale resource or unexplained level jump |
| 25–30 | 32/64/128/256/512 buffers as supported; rate changes, interface disconnect/reconnect; clear errors and safe mute/recovery |

Repeat tonal evaluation with expansive clean, edge-of-breakup, expressive drive, smooth lead and articulate high-gain captures. A model that does not clean up must not be “fixed” with automatic compensation. Compare level-matched listening manually while retaining raw input-drive calibration. Note that current abrupt device stop/emergency mute can click; never classify that as a tonal DSP property.

Acceptance requires no crashes/dropouts/non-finite output, useful device selection and safe failure recovery, and the owner's musical sign-off. Actual guitar processing, microphone permission interaction, disconnected-device behavior and this uninterrupted 30-minute session have not been verified by the agent. The known upstream lock gate must also be resolved before M1 completion.

UI visual review: normal and small-window 2× component snapshots and the separate settings window were inspected after the mockup-based skin update. Check keyboard focus, editable gain values, file chooser cancellation, long names/errors and resizing on the target display during the manual session.
