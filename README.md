# LUMEN

Independent guitar amplifier platform. **Concept and Design by @rolandolopez_gtr**.

Cycle 01 provides a portable C++20 NAM engine, offline WAV renderer and native ARM64 JUCE standalone prototype with a rack-style skin based on the supplied mockup. M0's supported-rate path is working; M1 is not acceptance-complete. See the [engineering roadmap](docs/ROADMAP.md) for the M0–M8 direction and acceptance gates, and [project status](docs/PROJECT_STATUS.md) for current evidence and outstanding work.

```sh
export PATH="$PWD/local/tooling/bin:$PATH"
cmake --preset release
cmake --build --preset release -j 6
ctest --preset release
open build/release/Lumen_artefacts/Release/LUMEN.app
```

First-time tooling and dependency instructions: [BUILD](docs/BUILD.md). Start muted, enable input permission, select your guitar interface and matching model sample rate, load a NAM file, then enable Monitor with listening output low. True bypass intentionally ignores both trims.

```sh
build/release/lumen-render --input local/recordings/guitar-di.wav \
  --model local/models/amplifier.nam --ir local/irs/cabinet.wav \
  --capture amp-only --output local/processed.wav --output-gain -12
```

Supported models: mono LSTM and classic WaveNet with a declared sample rate matching the device/input. Unsupported models and sample-rate mismatches produce errors. IRs can be converted to the processing rate. No model, IR or recorded guitar is shipped.

| Directory | Responsibility |
|---|---|
| `engine/core`, `engine/parameters`, `engine/neural` | Portable processing, lifecycle, parameters and validated NAM loading |
| `adapters/juce` | WAV I/O and offline IR conversion |
| `applications/standalone` | Native UI, Core Audio integration, background preparation |
| `tools/offline-renderer`, `tools/benchmarks` | CLI rendering, end-to-end smoke checks, timing |
| `tests` | Engine matrix, official-API comparison, allocation checks |
| `docs`, `docs/decisions` | Architecture, validation, decisions, handoff |
| `references` | Owner-supplied specifications (UI mockup now available) |
| `local`, `build` | Ignored assets/tooling/results and build outputs |

[Engineering roadmap](docs/ROADMAP.md) · [Architecture](docs/ARCHITECTURE.md) · [Testing and guitar checklist](docs/TESTING.md) · [Model compatibility](docs/MODELS.md) · [Real-time constraints](docs/REALTIME_CONSTRAINTS.md) · [Third-party licensing](docs/THIRD_PARTY_LICENSES.md)
