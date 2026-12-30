# Build and reproduce

Verified environment on 2026-12-29: macOS 27.2.1 (26B131), Apple M4 Max, ARM64, 36 GiB RAM, Apple Clang 17.0.0, Command Line Tools at `/Library/Developer/CommandLineTools`, Git 2.39.5, Python 3.11.17, Node 22.21.1. Node is not used in M0/M1. No full Xcode installation was required. CMake/Ninja were initially absent; a project-local virtual environment now supplies CMake 4.5.2 and Ninja 1.13.2. No system package installation was performed.

## Clean setup

```sh
python3 -m venv local/tooling
local/tooling/bin/pip install cmake==4.5.2 ninja==1.13.2
export PATH="$PWD/local/tooling/bin:$PATH"
cmake --preset release
cmake --build --preset release -j 6
ctest --preset release
```

CMake downloads immutable NAM and JUCE revisions and a hash-checked Eigen archive. A network connection is needed on first configure. The NAM root CMake project is deliberately not added: it builds upstream developer executables and changes directory-wide flags. We compile the pinned NAM source set into an object library and explicitly propagate objects to final links to retain architecture registrations. A2 dispatch remains disabled; generic upstream inference is used.

## Existing Cycle 01 dependency checkout

The initial recursive Eigen Git clone failed with a partial transfer. A verified archive of the same Eigen revision was used instead. These configure overrides reproduce the completed local build without downloading again:

```sh
export PATH="$PWD/local/tooling/bin:$PATH"
cmake --preset release \
  -DFETCHCONTENT_SOURCE_DIR_NAM="$PWD/local/nam" \
  -DFETCHCONTENT_SOURCE_DIR_JUCE="$PWD/local/juce" \
  -DFETCHCONTENT_SOURCE_DIR_EIGEN="$PWD/local/eigen" \
  -DLUMEN_EIGEN_DIR="$PWD/local/eigen" \
  -DLUMEN_TEST_MODELS="$PWD/local/models/upstream-lstm.nam;$PWD/local/models/upstream-wavenet.nam"
cmake --build --preset release -j 6
ctest --preset release
```

Local examples were extracted from the pinned official repository's `example_models/lstm.nam` and `example_models/wavenet.nam`. They are not tracked or packaged. To regenerate from that existing checkout:

```sh
git -C local/nam show c52bc01c510fefeb466b674a6f4441719f690177:example_models/lstm.nam > local/models/upstream-lstm.nam
git -C local/nam show c52bc01c510fefeb466b674a6f4441719f690177:example_models/wavenet.nam > local/models/upstream-wavenet.nam
```

## Outputs and execution

- `build/release/lumen-render` — headless renderer, `--help` lists options.
- `build/release/lumen-bench` — engine timing, arguments `model.nam [rate] [block]`.
- `build/release/lumen-reference` — compare a supported model with the official API.
- `build/release/lumen-tests`, `lumen-realtime-test` — automated checks.
- `build/release/liblumen_engine.a` — engine archive; CMake target also propagates NAM objects and includes. Do not link the archive alone.
- `build/release/Lumen_artefacts/Release/LUMEN.app` — development application, native ARM64, not notarized/distribution-ready.

```sh
open build/release/Lumen_artefacts/Release/LUMEN.app
build/release/Lumen_artefacts/Release/LUMEN.app/Contents/MacOS/LUMEN --smoke-test
python3 tools/offline-renderer/smoke.py --renderer build/release/lumen-render --model local/models/upstream-lstm.nam
build/release/lumen-reference local/models/upstream-wavenet.nam
build/release/lumen-bench local/models/upstream-wavenet.nam 48000 64
```

Smoke mode opens the native application muted and exits after two seconds. It does not request microphone input, load a model, or prove hardware processing.

## Sanitizers

```sh
cmake --preset sanitize \
  -DFETCHCONTENT_SOURCE_DIR_NAM="$PWD/local/nam" \
  -DFETCHCONTENT_SOURCE_DIR_JUCE="$PWD/local/juce" \
  -DFETCHCONTENT_SOURCE_DIR_EIGEN="$PWD/local/eigen" \
  -DLUMEN_TEST_MODELS="$PWD/local/models/upstream-lstm.nam;$PWD/local/models/upstream-wavenet.nam"
cmake --build --preset sanitize -j 6
ctest --preset sanitize
```

AddressSanitizer and UndefinedBehaviorSanitizer instrument engine/NAM and CLI code. On the observed macOS 27.2.1 / Apple Clang 17 environment, the ASan runtime hangs before main even for an empty program. ASan execution is blocked, not passed. The `ubsan` preset selects UndefinedBehaviorSanitizer alone; use the same configure overrides and replace `sanitize` with `ubsan` in commands above. Allocation interposition is deliberately separate from sanitizers. The sanitize preset omits the GUI. ThreadSanitizer/device concurrency testing remains pending. macOS ARM64 presets are primary; portable source has not yet been built on Windows/Linux. Benchmarks currently use POSIX `getrusage`.

Optional source formatting used project-local `clang-format==21.1.8` (`local/tooling/bin/pip install clang-format==21.1.8`).

## UI review snapshots

The native app can render its actual component tree to a local PNG for visual review without capturing the desktop or requesting microphone access. These commands start muted and exit after writing:

```sh
mkdir -p local/results
build/release/Lumen_artefacts/Release/LUMEN.app/Contents/MacOS/LUMEN --ui-preview local/results/lumen-skin.png
build/release/Lumen_artefacts/Release/LUMEN.app/Contents/MacOS/LUMEN --ui-preview local/results/lumen-skin-small.png --ui-small
build/release/Lumen_artefacts/Release/LUMEN.app/Contents/MacOS/LUMEN --ui-preview local/results/lumen-audio-settings.png --ui-settings
```

Preview output is 2× resolution. `--ui-small` uses a 960×600 component; normal content starts at 1200×750. `--ui-settings` exercises settings-window creation and teardown. This verifies rendering/lifetime paths, not mouse/keyboard or physical-device acceptance.
