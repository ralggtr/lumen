# Models, cabinets and calibration

Load local `.nam` files only. NAM is compiled directly from upstream 0.6.2. No waveshaper or substitute amplifier is used. File size is limited to 64 MiB. Validation checks file existence, JSON fields, NAM version, finite weights, supported dimensions, exact weight count, channel count and declared rate before model construction. Upstream warm-up runs outside audio processing. Invalid candidates never replace the active engine.

## Compatibility

- Mono LSTM: one input, one output, input size 1, up to 8 layers and 128 hidden units. Exact known configuration keys only.
- Classic mono WaveNet: up to 8 arrays, 64 channels, kernels up to 16, up to 32 dilations per array, bounded receptive field, Tanh/ReLU, optional classic gating, null post-stack head. Adjacent channels/head dimensions must match. Advanced fields are rejected explicitly.
- ConvNet, Sequential, Container, slimmable/FiLM/condition-DSP/advanced-head WaveNets and multichannel models are not enabled. Supporting them requires validation and allocation/reference tests first.
- Models must declare a positive sample rate exactly equal to the engine/input rate. Unknown rate and mismatch are errors. Never infer 48 kHz from a filename or typical practice. Streaming SRC is outstanding; select the model's actual rate on the interface or prepare an input recording at that rate outside LUMEN.

Each engine has independent state. Reset recreates the network and prewarms; processing retains recurrence across blocks. Generic NAM inference is used, without changing upstream global activation modes. Model version and raw metadata are exposed in renderer JSON; no calibration/loudness field automatically alters sound.

## Calibration

Upstream `HasInputLevel/GetInputLevel` and `HasOutputLevel/GetOutputLevel` expose calibration in dBu RMS corresponding to 0 dBFS peak for a 1 kHz sine. `HasLoudness/GetLoudness` is a separate output-loudness measurement. Raw `input_level_dbu`, `output_level_dbu`, loudness and descriptive metadata are retained. Do not equate loudness with calibration or use it to normalize every model.

If interface full-scale input calibration and model input calibration use the same convention, a starting manual trim is **interface full-scale dBu minus model input-level dBu**. Verify the interface's Hi-Z gain setting and measurement convention; an unknown interface calibration cannot be inferred from peak meters. Keep listening output independent. Changing model or hardware input gain requires rechecking calibration. Input trim is not a substitute for preventing ADC clipping.

## Capture classification and cabinets

Capture classification is explicit user state: unknown, amplifier-only or full-rig. The upstream `gear_type=amp` field does not establish whether a speaker/microphone was included. M1 therefore does not infer cabinet presence from that label. Only amplifier-only classification permits loading an IR. Unknown/full-rig plus an active IR is rejected; the CLI can explicitly bypass the cabinet without loading it. Remove the IR before changing GUI classification. Reconfirm classification when changing models.

IRs must be mono WAV, finite, nonempty, 8–192 kHz, at most two seconds. WAV decoding occurs outside the engine. Rate conversion is offline windowed sinc with an anti-alias low-pass and density compensation; no peak or energy normalization. Zero extension at the finite IR boundaries can alter a transient at the first tap, so native-rate IRs are preferred for strict references. Coefficients are passed to NAM Linear at the engine rate, avoiding its separate cubic resampling path. Added algorithmic latency is zero; leading silence in an IR remains intentional signal delay.

The renderer emits stereo IEEE float32 WAV and JSON diagnostics. Peaks above 1 are preserved in the file; reduce listening output before auditioning. It currently renders exactly the input duration, truncating cabinet/model tails. Inputs are bounded to ten minutes and loaded into memory. Existing output files are refused. Non-finite detection causes a nonzero exit without writing output. CLI cabinet bypass skips IR loading entirely; UI bypass keeps the prepared convolution state running.

## Assets and provenance

No captures, IRs or recordings are committed. The local upstream LSTM example identifies itself as “Test LSTM”, modeled by Steve, Darkglass Microtubes 900 v2, 48 kHz, with calibration metadata. The WaveNet example is also a small upstream test asset. They demonstrate actual NAM file loading and inference, not suitability for LUMEN's target tones. Record hashes/provenance and commercial permissions for any model chosen for a distributable product; code licensing alone does not establish capture/IR redistribution rights.
