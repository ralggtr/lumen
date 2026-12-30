# ADR-001 — Portable audio engine boundaries

Status: accepted for M0/M1, 2026-12-29.

The same graph must run without GUI, DAW or hardware and later support multiple host instances. A JUCE AudioProcessor as the core would simplify plugin wiring but would prematurely couple offline/embedded processing to host abstractions.

Decision: a concrete C++20 Engine owns NAM, cabinet and parameter ramps. Its interface is mono input, stereo planar output, explicit sample rate and max block. WAV/device/UI code stays outside. Use NAM/Eigen directly; no new virtual DSP hierarchy is needed for a fixed graph. Engine supports independent instances; each has one processing owner.

Consequences: device and future host adapters must implement their own parameter/resource bridge. The engine's headers currently expose NAM metadata types; hide these behind a small metadata value type before promising a stable public ABI. Compile-time portability is designed, not yet proven on non-macOS targets.
