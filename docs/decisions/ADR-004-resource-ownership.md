# ADR-004 — Real-time resource ownership

Status: accepted prototype lifetime strategy, 2026-12-29.

Prepare candidate resources on one worker using copies of request state. A future returns unique ownership to the message thread. After validation and rate recheck, remove the device callback and wait for in-flight processing outside audio. Install the candidate, destroy the old graph on the message thread and reattach. Fade monitoring in. If preparation fails, preserve the old graph and report an error.

Atomic shared_ptr was rejected because final reference release can destroy model/convolution resources inside the callback, and its implementation need not be lock-free. An SPSC exchange/retirement queue could avoid device interruption, but adds handoff and shutdown states before they are justified. A short explicit swap interruption is acceptable for this prototype; seamless model crossfades remain future work.

Reset recreates NAM state off-thread instead of trusting every architecture's Reset to restore hidden recurrent initial conditions. Shutdown detaches callbacks before engine destruction and joins any remaining worker off-thread. This ownership protocol does not cure upstream JUCE callback locks; see REALTIME_CONSTRAINTS.
