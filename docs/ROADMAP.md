# LUMEN engineering roadmap

Updated: 2026-12-30 · Concept and Design by @rolandolopez_gtr

**First objective: hear a real guitar through our own amplifier, with natural dynamics and reliable low-latency processing.** The long-term destination is one reusable audio engine powering desktop applications, plugins and a dedicated hardware processor.

This roadmap translates the owner's written engineering brief into milestones and review gates. The original `references/architecture/LUMEN-Roadmap.pdf` and architecture PDF remain unavailable; this document does not claim to reproduce them. Reconcile them when supplied. The [supplied UI mockup](../references/design/lumen-reference.png) establishes visual direction, not implemented processing features.

**Implementation is currently authorized for M0 and M1 only.** M2–M8 and the research tracks below express product direction and proposed acceptance gates. Adding this roadmap or merging its PR does not authorize those implementations. There are no committed delivery dates, hardware specifications, budgets or production volumes.

## Product direction

LUMEN should support expansive cleans, warm edge-of-breakup response, expressive overdrive, smooth fusion leads and articulate high gain. Guitar-volume cleanup, picking response, chord definition, sustain and natural decay are acceptance criteria throughout the project—not features to add after the technology is finished.

The platform is intended to grow toward:

- Standalone desktop amplification and VST3/Audio Unit plugins using the same portable engine.
- Loadable NAM amplifier models and an original programmable tube-preamp architecture.
- Independent power-amplifier modeling, cabinet/microphone simulation and studio effects.
- MIDI and external controllers, followed by a standalone embedded floor processor.

Fender Hot Rod DeVille, Laney Lionheart, Marshall Plexi/JCM, Bogner Ecstasy and Mesa/Boogie TriAxis are tonal and engineering references. LUMEN retains its own identity. No schematic analysis, circuit equivalence or tonal fidelity is claimed from a reference name alone.

## Milestone map

| Milestone | Deliverable | Exit gate | Current state |
|---|---|---|---|
| **M0 — Reference audio engine and offline rendering** | Headless C++ engine; validated NAM loading; optional cabinet IR; offline renderer; repeatable reference tests | Real NAM processing succeeds; cabinet works; numerical results and latency are reproducible; supported configurations and build/run commands are documented | Working same-rate slice; acceptance scope remains open |
| **M1 — Standalone desktop amplifier** | Native macOS ARM64 application with device/channel/rate/buffer selection, trims, model/IR loading, bypass, meters and clear errors | Actual guitar processing and resource failure recovery verified; automated tests pass; strict callback safety issues resolved; owner completes a 30-minute playing stability test | Functional prototype and mockup-based skin; acceptance pending |
| **M2 — VST3 and Audio Unit integration** | Thin host adapters around the validated shared engine | Standalone/offline/plugin processing agrees; host lifecycle, automation, state restoration, multiple instances and latency reporting pass a documented host matrix | Not started; not authorized |
| **M3 — External controllers and MIDI** | Controller mappings, MIDI input and supported external hardware integration | Predictable control response; reconnect/error handling; bounded event processing; controller activity does not compromise audio deadlines | Not started; not authorized |
| **M4 — Standalone embedded hardware bench prototype** | Shared engine running on an embedded Linux ARM64 development platform with audio I/O | Representative models/IRs meet measured compute, memory, latency and thermal budgets; sustained operation and recovery verified on the bench | Not started; not authorized |
| **M5 — Functional floor processor prototype** | Playable integrated prototype with enclosure, controls, display and audio connections | End-to-end musician workflow, foot-control usability, startup/recovery and extended playing stability accepted | Not started; not authorized |
| **M6 — Custom electronics engineering validation** | First custom electronics implementing the measured audio/control/power requirements | Electrical, audio-noise/headroom, power, thermal and protection requirements verified; board defects documented and corrected | Not started; not authorized |
| **M7 — Design validation and pilot production** | Production-intent design and a limited pilot manufacturing process | Mechanical/electrical/firmware validation, applicable compliance, manufacturing tests, calibration, yield and service procedures reviewed | Not started; not authorized |
| **M8 — Commercial hardware product** | Supported, manufacturable LUMEN processor | Release acceptance, licensing, applicable approvals, supply/manufacturing readiness, update/recovery, documentation and support ownership established | Not started; not authorized |

Later hardware gates are proposed engineering criteria for owner review. Applicable compliance and production requirements depend on the eventual design and markets; neither is selected yet.

```mermaid
flowchart LR
    M0["M0 · Reference engine"] --> M1["M1 · Desktop amplifier"]
    M1 --> M2["M2 · VST3 / AU"]
    M2 --> M3["M3 · Controllers / MIDI"]
    M3 --> M4["M4 · Embedded bench"]
    M4 --> M5["M5 · Floor prototype"]
    M5 --> M6["M6 · Electronics validation"]
    M6 --> M7["M7 · Design / pilot"]
    M7 --> M8["M8 · Commercial hardware"]
```

The sequence protects the investment in the engine: validate sound and timing on desktop, measure the real workload on development hardware, then design custom electronics. Do not select a processor or design a custom board using the tiny example-model benchmarks alone.

## Where we are now

The engine, renderer and native app build. Real upstream LSTM and classic WaveNet examples process successfully and match the pinned official NAM C++ API in the tested same-rate path. Optional cabinet convolution and offline IR rate conversion work. The supplied mockup has been adapted to the functional M1 controls.

This is engineering evidence, not full product acceptance. Important gaps remain:

- NAM/device/input rates must match. Bidirectional streaming sample-rate conversion is not implemented; unknown and mismatched model rates are rejected explicitly.
- JUCE's device callback infrastructure takes blocking locks and may resize scratch storage. Allocation checks for our engine do not establish strict safety for the whole callback.
- Physical guitar throughput, channel routing, permission interaction, device disconnection/reconnection and the owner's 30-minute playing test remain unverified.
- AddressSanitizer execution is blocked by a reproduced toolchain/runtime startup issue; UBSan passes. Device concurrency validation and broader malformed-model testing remain outstanding.
- Small upstream examples do not establish performance or musical suitability for representative production-size amplifier captures.

[PROJECT_STATUS.md](PROJECT_STATUS.md) is the evidence ledger for exact results and known limitations. This roadmap describes direction and exit gates; it does not replace that ledger.

## Next work: close M0 and M1

Work in this order, allowing independent validation tasks to proceed without expanding milestone scope:

1. **Establish an owner-approved listening baseline.** Select a guitar/interface, supported NAM model and cabinet if needed. Record provenance, sample rate, input calibration and gain settings. Follow the [first-sound procedure](TESTING.md#first-guitar-sound) at low listening volume. A matching-rate configuration can be evaluated now; log current limitations.
2. **Resolve the full device-callback safety boundary.** Review a narrowly scoped Core Audio adapter or an upstream solution. Define resource ownership, quiescence, buffer limits and failure silence before implementation. Validate allocation, contention and teardown behavior; retain the portable engine boundary.
3. **Complete sample-rate handling.** Add stateful, band-limited conversion into and out of the model's required rate. Preserve model/resampler history across variable blocks; specify latency, bypass alignment, reset, tails and error handling. Validate the 44.1/48/96 kHz combinations against a trusted reference. Do not silently run a capture at the wrong rate.
4. **Validate representative workloads and failure recovery.** Measure the entire callback with realistic models and IRs at 32/64/128/256/512 frames, including odd blocks. Exercise failed resource loads, device loss, sample-rate changes and independent instances. Resolve or isolate the ASan environment issue and record what remains untested.
5. **Complete the owner's musical and stability acceptance.** Evaluate guitar volume at 10, 7, 4 and 2; soft/aggressive picking; chords, legato, palm muting, sustain and decay. Complete the documented 30-minute session and record results and defects.
6. **Review the milestone evidence and request the next scope.** Mark accepted criteria only with supporting results. M2 starts after M1 acceptance and explicit owner authorization.

The skin PR contributes presentation and a clearer project plan. Its merge does not complete these audio/device acceptance tasks.

## Amplifier and DSP research tracks

The owner allows custom DSP/preamp research to progress independently after initial engine validation. The tracks below define that future direction; work packages and their acceptance criteria still require owner agreement. None is implemented by the current skin or this roadmap.

### Multiple amplifier models

The existing path selects supported local NAM captures. Future model coverage should span the desired tonal families and be evaluated with authorized assets and calibrated inputs. A capture reproduces a particular operating configuration; loading it does not automatically expose the captured amplifier's channels or tone controls. Expand NAM architecture support only with configuration validation, reference comparisons, resource limits and real-time checks.

### Programmable preamp, including TriAxis-inspired research

Study the supplied schematic when it becomes available, establish reference measurements and propose an original programmable preamp with explicit gain-stage, voicing and tone-control behavior. Distinguish circuit-based research from selecting different NAM captures. Define how nonlinear stages, sample rates and aliasing will be validated before committing a topology or control set. The mockup's Rhythm/Lead modes and A/B/C variations are design proposals, not currently modeled channels.

### Independent power amplifier

Research a separately controllable power-amplifier stage and its interaction with the preamp and cabinet. Parameters such as drive, sag, depth, presence and valve-family voicing need defined behavior and measurable/listenable acceptance before being exposed. No specific circuit method, valve equivalence or parameter mapping is selected yet.

Proposed processing alternatives:

```text
Input → NAM complete amplifier capture ───────────────→ Cabinet → Output
      → Programmable preamp → Independent power amp ──→ Cabinet → Output
      → NAM preamp-only capture → Power amp ──────────→ Cabinet → Output
      → NAM full-rig capture ──────────────────────────────────→ Output
```

These are future routing alternatives, not the current fixed graph. Before enabling them, refine capture classification to **preamp-only**, **complete amplifier without cabinet**, **full rig including cabinet**, and **unknown**. The current implementation only distinguishes amplifier-only/full-rig/unknown for cabinet safety. Never append a second power amp or cabinet merely because metadata is missing.

### Cabinet/microphone simulation and effects

Build on validated IR loading toward controlled cabinet/microphone choices and interaction. Add effects incrementally with bypass, tails, gain staging and resource/CPU accounting. Compression or gating must remain deliberate user choices; automatic normalization, always-on dynamics processing or manufactured volume-knob cleanup would violate the product's musical priorities.

These capabilities can serve both desktop and embedded products once validated. Custom electronics should follow bench validation of whichever DSP workload is selected for the hardware release.

## Frontend and platform direction

The native JUCE editor is the current audio-validation frontend. The long-term Vue 3/TypeScript/Vite/WebView direction remains viable because processing, parameter IDs and resource preparation are independent of presentation. Settle frontend timing after the core acceptance work; no date or mandatory migration milestone is assigned here. The complete mockup becomes functional progressively as its processing features are accepted.

Windows x64, Linux and embedded Linux ARM64 remain future targets. Preserve portable engine interfaces now, then add platform builds, audio/host adapters and target-specific validation when that scope is authorized. Audio Unit is a macOS target; cross-platform portability does not imply every format is available on every OS.

## Rules that apply at every gate

- Preserve player dynamics. Keep input drive separate from final listening volume, and use manual calibration rather than hidden gain compensation.
- Keep GUI, JavaScript, device/host/controller protocols and resource preparation outside the portable processing graph. Maintain independent instances and stable parameter identifiers.
- Keep allocation, blocking synchronization, parsing, file access, logging and resource destruction out of real-time processing. Audit upstream boundaries too.
- Report mean and tail processing times, memory and algorithmic latency for the actual workload. Measure analog round-trip latency separately from callback period.
- Pin dependencies, record asset provenance, and resolve code/model/IR licensing before distribution. Commercial hardware also needs an appropriate manufacturing, compliance and support plan.
- Use evidence to close milestones. The owner is the primary technical reviewer and audio evaluator; automated tests cannot sign off on musicality or physical playing stability.

## Decisions to make before later implementation

Representative amp/cabinet assets, finer capture classification, preamp/power-amp research methods, frontend timing, controller protocols, embedded compute/audio I/O, power/thermal budgets, manufacturing approach, target markets and distribution/licensing basis remain open. Document decisions in [ADRs](decisions/) when evidence supports them rather than turning illustrative mockup controls into requirements by accident.

Maintain this roadmap when milestone scope or sequencing changes. Keep actual completion/results in [PROJECT_STATUS.md](PROJECT_STATUS.md), system boundaries in [ARCHITECTURE.md](ARCHITECTURE.md), and acceptance procedures in [TESTING.md](TESTING.md).
