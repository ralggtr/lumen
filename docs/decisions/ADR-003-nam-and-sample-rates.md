# ADR-003 — NAM inference and sample-rate handling

Status: accepted limited compatibility; streaming SRC deferred, 2026-12-29.

Use NeuralAmpModelerCore directly, pinned to 0.6.2. Inspect actual APIs rather than assuming the older single-pointer process signature. The build propagates architecture registration object files into final binaries; merely linking a static archive can discard the registrars.

Validate configuration dimensions, exact weight counts, finite values, channel count and known architectures before constructors consume unchecked weight iterators. Initially accept mono LSTM and classic WaveNet; reject extensions rather than hoping they are compatible. Keep upstream ordinary activation arithmetic; do not mutate global fast-tanh state.

A network's temporal behavior depends on its training rate. Resetting it at a device rate is not generally resampling it. Require exact model/device/input rate and reject unknown/mismatched rates. This enables truthful same-rate reference validation. Stateful, band-limited bidirectional streaming SRC remains an explicit M0 extension; linear interpolation or assuming 48 kHz was rejected.

Cabinet IRs are different: coefficients can be resampled during preparation. Use windowed-sinc anti-alias conversion with density scaling, no peak normalization, and zero-extension boundary policy. Use upstream zero-added-latency Linear convolution at the processing rate. Reference tests use matched rates and zero alignment offset; hardware and IR intrinsic delays are separate.
