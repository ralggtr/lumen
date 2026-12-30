# Project status — Cycle 01

Updated: 2026-12-30. Scope: M0 and M1 only. Product owner: @rolandolopez_gtr.

The [engineering roadmap](ROADMAP.md) records the M0–M8 sequence, acceptance gates and future amplifier/DSP research. This status document records implementation evidence. Only M0/M1 implementation is authorized.

**M0 has a working, tested same-rate NAM rendering slice. M1 is a compiled, launch-tested prototype, not acceptance-complete.** Do not infer physical guitar validation, hard real-time compliance or commercial readiness from successful engine tests.

## Reference availability

At initialization, all four requested files were absent. On 2026-12-30 the owner supplied the UI mockup; current availability:

- `references/architecture/LUMEN-Architecture.pdf`
- `references/architecture/LUMEN-Roadmap.pdf`
- `references/design/lumen-reference.png` — now supplied, saved unchanged and visually reviewed
- `references/schematics/boogie_triaxis.pdf`

Architecture/roadmap PDFs and the schematic remain unavailable. The written brief and supplied graphical mockup are the available specifications. Reconcile missing documents when supplied; do not invent TriAxis circuit behavior. Local models/IR/recording directories were initially empty.

## Implemented

- C++20 engine independent of JUCE, with explicit preparation configuration, processing, off-thread reset/release and independent instances.
- Actual NeuralAmpModelerCore inference; local mono LSTM/classic WaveNet validation, metadata, training-rate checks, initialization/warm-up and persistent block state.
- Smoothed input/output gain; exact steady true bypass; state-preserving smoothed cabinet/global bypass; safe absent model, finite checks and fault mute.
- Optional mono WAV IR, offline anti-aliased rate conversion and upstream zero-added-latency partitioned convolution.
- Stereo float WAV renderer with JSON diagnostics, output collision refusal and nonzero failure exits; actual end-to-end WAV regression harness.
- Native ARM64 JUCE application: Core Audio device/rate/buffer and channel selection, input permission declaration/request, muted startup, model/IR selectors, classification, input/output gain, bypasses, actual audio meters, errors and model name.
- Background graph preparation, message-thread callback quiescence/install/reclamation, retained previous configuration on failed loads, mismatch mute and monitoring fade-in.
- CMake/Ninja, CTest, Release and ASan/UBSan presets, reference comparisons, allocation checks, timing utility, five ADRs and persistent AGENTS instructions.

## Build and artifacts

See [BUILD.md](BUILD.md) for exact clean and existing-checkout commands. Quick local reproduction:

```sh
export PATH="$PWD/local/tooling/bin:$PATH"
cmake --build --preset release -j 6
ctest --preset release
open build/release/Lumen_artefacts/Release/LUMEN.app
```

CLI: `build/release/lumen-render`. GUI: `build/release/Lumen_artefacts/Release/LUMEN.app`. Reference/benchmark/test executables are alongside the renderer. Both application and renderer verified as Mach-O ARM64. The application Info.plist includes `NSMicrophoneUsageDescription`. Build artifacts remain local and are excluded from version control. Cycle 01 source and documentation are prepared as the initial repository commit; the user has authorized uploading the project source.

Toolchain: macOS 27.2.1, Apple M4 Max, 36 GiB, Clang 17.0.0, CLT, Git 2.39.5; project-local CMake 4.5.2/Ninja 1.13.2. Node 22.21.1 is available but unused. The initial recursive Eigen clone failed; CMake now uses a SHA-256-verified archive of NAM's pinned Eigen revision. Dependencies and assets remain under ignored local/build directories.

## Recorded validation

- Release engine suite: **39,236 explicit checks passed** across required rates/buffers and additional boundaries.
- Release CTest with two upstream example models: **5/5 passed** (engine, two reference comparisons, two allocation/deallocation tests).
- Reference residual: max/RMS/relative RMS **0** for both upstream examples, 75,066 samples each, zero alignment shift; tolerance max 1e-6.
- CLI smoke: **7 cases passed**, four block sizes plus mismatched-rate cabinet rendering and rejection paths; output files read and verified independently by Python.
- Native app: muted launch and two-second orderly-exit smoke **passed**, including after background loader/fade changes. No microphone or guitar was exercised.
- ASan build succeeds, but execution **blocked**: runtime hangs before main in sanitizer shadow-memory initialization. An empty `int main(){return 0;}` program compiled with the same Clang/ASan also timed out. Sampled stack saved in `local/results/sanitizer-sample.txt`. Do not count these tests as passed.
- UBSan-only Debug build: **3/3 tests passed**, including the engine matrix and both upstream references; no undefined-behavior diagnostics. ASan remains blocked independently.

Raw local reports: `local/results/reference-lstm.json`, `reference-wavenet.json`, `offline-smoke.json`, `bench-lstm.json`, `bench-wavenet.json`. CTest logs: `build/{release,sanitize}/Testing/Temporary/LastTest.log`.

## Release engine measurements

48 kHz, 64 frames, 1,000 warm-up + 20,000 measured blocks, M4 Max; no cabinet. These are tiny upstream examples, not representative production amplifier benchmarks. Measurements include OS scheduling noise and were taken during development activity.

| Metric | Upstream LSTM | Upstream WaveNet |
|---|---:|---:|
| Mean µs | 3.255 | 3.861 |
| p99 µs | 4.000 | 4.750 |
| p99.9 µs | 9.125 | 6.458 |
| Maximum observed µs | 113.750 | 147.083 |
| Mean share of 1,333.33 µs period | 0.244% | 0.290% |
| Prepare/load ms | 1.392 | 0.309 |
| Peak process RSS bytes | 2,473,984 | 2,670,592 |
| Added algorithmic latency | 0 samples | 0 samples |

The benchmark reports engine processing-period utilization, not total application CPU. RSS is process high-water memory, not incremental model allocation. Complete callback timing, representative larger models, cabinet workload and measured analog round-trip latency remain pending. Another upstream model lacked a training rate and was correctly rejected; its rate was not fabricated.

## Known limitations and technical debt

1. **Strict real-time M1 blocker:** pinned JUCE AudioDeviceManager/CoreAudio callback paths take blocking locks and may resize scratch storage. Our engine/adapter callback adds no locks; this is not a complete callback guarantee. See REALTIME_CONSTRAINTS and ADR-002.
2. **Streaming NAM SRC not implemented.** Model/input/device rates must match; unknown rates fail. 44.1/48/96 kHz engine tests use fixtures declared at each respective rate. Do not claim a 48 kHz capture runs correctly at 44.1/96 kHz.
3. Advanced NAM architectures/configurations explicitly unsupported; model file fuzzing and broader corpus tests remain. No production-size guitar model performance claim.
4. Hardware/permission interaction, guitar throughput, output routing, disconnect recovery and 30-minute playing acceptance are unverified. GUI/device concurrency stress and ThreadSanitizer remain pending.
5. UI now follows the supplied mockup using procedural tolex, chrome rack borders, silver rotary controls, amber readouts and mint indicators. It is an M1 adaptation with functional controls only; the full preamp/power-amp/FX/preset layout and Vue/WebView remain future work. Model swaps briefly interrupt audio; no crossfade between entire graphs.
6. Renderer is in-memory, mono input, ten-minute maximum, stereo float output, input-length tail truncation. IR limit two seconds; conversion boundary policy documented. Sample-rate mismatch conversion is not hidden in the renderer.
7. Device adapter currently resides with the UI component. Extract a service when replacing the strict callback boundary; do not build a speculative framework first.
8. Model/IR distribution rights, JUCE commercial basis, complete linked-code licence inventory, signing and notarization are not resolved. No project licence selected.
9. Benchmarks currently use POSIX process metrics; Windows/Linux source builds not verified. Portable engine design is not platform certification.

## Next recommended task

First obtain an owner-approved guitar capture and cabinet (if needed), select matching interface rate, and run the first-sound procedure in [TESTING.md](TESTING.md) at low volume. In parallel engineering order, resolve the strict Core Audio callback locking/storage boundary, measure the whole callback with that representative model, then execute the documented 30-minute stability and dynamics test. Implement and validate streaming SRC before claiming arbitrary interface-rate compatibility. Reconcile missing reference documents when supplied. Stop at M1; M2 is not authorized.

## Final self-review

Reviewed engine boundaries, model validation, allocation paths, parameter/thread ownership, graph lifetime, failure preservation, dependency licensing and test coverage. Fixed static-registration linking, moved resource preparation to a worker, restored buffers on reset-after-release, made release free processing scratch storage, bounded chunk offset progression, and validated IR source rates before conversion. Added regression coverage for lifecycle reuse. Upstream device locks, blocked ASan and hardware acceptance remain explicit gaps rather than claimed successes.

## M1 skin update — 2026-12-30

Adapted the supplied mockup to the actual M1 controls in three rack sections: Neural Amplifier, Cabinet Studio, Audio & Output. Added a separate Audio Settings window, segmented input/output meters, editable amber gain readouts, silver knobs, mint selected states, textured frames and the required design credit. The editor scales with window size and retains existing signal routing and parameter bindings. Skin and meter presentation are separate from DSP.

Validation: native ARM64 Release rebuild passed; CTest 5/5 passed. Rendered and visually reviewed actual component snapshots at 1200×750 and 960×600, both at 2× resolution, plus audio-settings content. Fixed initial readout styling and status-message encoding found during that review. UI snapshots are ignored local artifacts (`local/results/lumen-skin.png`, `lumen-skin-small.png`, `lumen-audio-settings.png`). Hardware interaction acceptance remains pending; screenshots do not prove audio performance.
