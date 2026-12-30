# ADR-005 — Parameter management strategy

Status: accepted for M0/M1, 2026-12-29.

Stable IDs are `input.trim_db`, `output.trim_db`, `engine.bypass`, `cabinet.bypass`. The engine receives a plain Parameters value at each block; the app bridges scalar UI values with lock-free atomics. DSP owns its ramps. No global mutable parameter store, JavaScript access or UI object enters audio processing.

Input/output gains are independent, finite, bounded to -60..+24 dB and smoothed in linear amplitude over 10 ms. Cabinet/global bypass crossfade over 10 ms with processing state kept running. At steady global bypass, dry mono input is duplicated exactly and both trims are ignored. Monitor mute/fade is a separate application safety state, outside true-bypass semantics.

A host parameter tree/APVTS would simplify M2 automation but couples the core to JUCE/plugin concepts too early. A generic event bus or speculative modulation graph adds no benefit for four parameters. Independent atomic reads are acceptable for these controls; a future preset must use a coherent transaction rather than pretending these reads are atomic as a group. Persistence and host automation are not implemented.
