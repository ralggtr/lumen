# Real-time contract and audit

`Engine::process` requires valid, writable left/right buffers for nonzero frame counts and one exclusive processing owner. Input may be null (silence). Distinct planar outputs are expected; input/output aliasing is supported for the normal mono path. Zero/negative counts return without dereferencing pointers. Buffers may exceed the prepared model maximum and are processed in bounded chunks. The device adapter has 8,192-frame fixed scratch buffers and mutes larger callbacks explicitly.

Processing performs no file/GUI/network operations, logging, parsing, ownership transfer, explicit locking or dynamic allocation in LUMEN code. Scalar parameter targets are sampled per block; gain conversion is per block, ramps per sample. CPU denormal mode is scoped and restored. Input non-finites become zero and are counted; non-finite or unrepresentable output latches a mute until non-RT reset/reload. There is no limiter, AGC, gate or automatic gain normalization.

All graph preparation, model warm-up, IR conversion, reset, release and destruction must occur with exclusive non-RT ownership. Never call `reset` in a callback: it parses/reloads the model. Constructor failures leave existing graph ownership untouched.

## Ownership and synchronization

UI parameter stores are lock-free scalars on the verified ARM64 target; independent values need not be a transactional preset. The worker sees copied resource requests and produces a unique-owned graph. Message thread polls future readiness without blocking, removes the JUCE callback (waiting outside audio), swaps unique ownership and destroys the retired graph, then reattaches. No shared_ptr destruction occurs on audio. Meter data read directly from `Engine` belongs to its processing owner; only copied atomic meters cross to UI.

The application starts and reconnects muted. Monitor enable and graph reattachment fade in over 10 ms; emergency disable/device error mutes immediately. True bypass is exact at steady state, except non-finite sanitization and the application monitor mute/fade. Output can exceed unity; the user must set listening gain manually. A hardware input clipping before the engine cannot be repaired here.

## Outstanding acceptance blocker: upstream device locks

Pinned JUCE `AudioDeviceManager::audioDeviceIOCallbackInt` takes `audioCallbackLock` and calls `tempBuffer.setSize`; its Core Audio `audioCallback` also takes `callbackLock`, and combined-device callbacks take additional locks. Thus allocation-free LUMEN processing does **not** establish a lock-free complete callback. This is a known strict-M1 requirement gap. Do not describe this build as hard real-time safe or M1 complete.

The lifetime strategy is safe under JUCE's locking contract, but contention and first-buffer resizing remain possible upstream. A follow-up must either introduce/audit a narrowly scoped native Core Audio adapter with preallocated storage and explicit stop/quiescence semantics, or obtain a reviewed upstream nonblocking solution. Simply changing locks to try-locks is not sufficient without defining silence, buffer ownership and teardown behavior. Do not patch a pinned dependency opportunistically.

## Evidence and limits

`lumen-realtime-test` uses the pinned upstream allocator instrumentation, verifies the tracker itself, then checks malloc/free/realloc/new/delete during LSTM or WaveNet plus a 4,096-tap FFT cabinet. It covers gain/bypass changes, zero, odd and oversized blocks. Both local examples passed. Instrumentation does not prove all third-party code or all allocators are covered; it is not a device-callback contention test.

Release builds use ordinary IEEE floating-point flags, not fast-math. Tests also check long FFT convolution against direct convolution. Sanitizers and musical stability are separate acceptance gates. Measurements are engine wall-clock durations, not complete callback measurements, OS scheduler guarantees or analog round-trip latency.
