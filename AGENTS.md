# LUMEN engineering instructions

Concept and Design by @rolandolopez_gtr. The product owner is a senior engineer and guitarist.

Read docs/ROADMAP.md, docs/PROJECT_STATUS.md, docs/ARCHITECTURE.md, docs/REALTIME_CONSTRAINTS.md and the relevant ADR before editing. Inspect all newly supplied references. Four expected reference files were absent at Cycle 01 initialization. The owner supplied the UI mockup on 2026-12-30; it is now saved and reviewed at references/design/lumen-reference.png. Architecture/roadmap PDFs and schematic remain absent. The current written specification is summarized in these documents.

Authorized milestone scope: M0 headless engine and M1 standalone only. Do not implement plugins, MIDI, controllers, embedded targets, custom preamp research or final WebView frontend without a new instruction. Do not publish, push, distribute artifacts, or change system tooling without authorization. Use ignored local/ for tooling, models, IRs, recordings and reports. Never commit captures or recordings merely because they are reachable locally.

Portable engine code must not depend on JUCE, UI, JavaScript, device APIs or DAW APIs. Keep stable parameter IDs. Prefer RAII, unique ownership and small concrete types. No AGC, normalization, compression, gate or automatic gain compensation. Preserve dynamics and separate input drive from listening output.

Audio processing must not parse, allocate, free, lock, log, access files or touch UI. All lifecycle methods are non-real-time and require quiescence. Never use atomic shared_ptr as an ownership shortcut. Document upstream callback limitations as well as our own. Validate model configurations and weight lengths BEFORE entering upstream constructors. Do not loosen architecture validation without malformed-input, numerical, allocation and sanitizer checks.

Pin immutable dependency revisions. Inspect actual upstream APIs before integration. Do not add fast-math: finite detection and numerical reproducibility depend on ordinary IEEE behavior. Rebuild Release and run relevant CTest tests after changes; use sanitizers for memory safety and Release only for timing. Keep a working vertical slice, and report failures honestly. Hardware and musical acceptance require the owner; a synthetic signal is not a guitar evaluation.

Keep ROADMAP aligned when milestone scope or sequencing changes; a roadmap entry is not implementation authorization. Update PROJECT_STATUS and relevant docs/ADRs with changes, limitations, commands, results and next task. Do not mark M1 done while its strict callback-lock issue or physical 30-minute test remains pending.
