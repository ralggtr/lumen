# Dependencies and distribution considerations

No LUMEN project licence has been selected and no build was published. These notes inventory engineering dependencies; the owner must choose the product's licensing/distribution basis before release.

| Component | Pin | Licence / implications |
|---|---|---|
| NeuralAmpModelerCore 0.6.2 | `c52bc01c510fefeb466b674a6f4441719f690177` | MIT; retain upstream copyright and permission notices |
| JUCE 8.0.18-security | `e929d107f59a7d14d826236bbe66fcc4ee46fdc8` | Framework modules dual licensed AGPLv3 / commercial JUCE licence; proprietary distribution requires an appropriate commercial basis instead of assuming unrestricted use |
| Eigen | `bc3b39870ecb690a623a3f49149a358b95c5781d` (NAM's pinned submodule revision) | MPL-2.0 for core; preserve notices and observe covered-file source obligations; audit included optional files before distribution |
| nlohmann/json 3.12.0 | Bundled at NAM pin | MIT; retain notice |
| CMake 4.5.2 / Ninja 1.13.2 | Project-local build tools | Build-time tooling only; not bundled with application |

Eigen archive SHA-256: `5f6557d1aca6e959a4b955c55f2935261fd30de59c0c79e35bc6d5cbe1de22d1`.

Official sources inspected:

- [NAM source and licence](https://github.com/sdatkinson/NeuralAmpModelerCore/tree/c52bc01c510fefeb466b674a6f4441719f690177), including README, DSP/get_dsp/nam_file/Linear implementations, tools/render and allocation tests.
- [Pinned JUCE licence and dependency inventory](https://github.com/juce-framework/JUCE/blob/e929d107f59a7d14d826236bbe66fcc4ee46fdc8/LICENSE.md), CMake APIs, WAV writer, device manager and Core Audio implementation.
- [JUCE 8 EULA](https://juce.com/legal/juce-8-licence/), reviewed 2026-12-29. Licence type, revenue/funding conditions, developer seats and continued distribution conditions need owner review; no eligibility or purchase is assumed.
- [Eigen pinned source](https://gitlab.com/libeigen/eigen/-/tree/bc3b39870ecb690a623a3f49149a358b95c5781d); `COPYING.MPL2` and source notices remain in dependency checkout.

JUCE includes additional dependencies with their own notices (e.g. text shaping, image codecs, compression and platform code). Its pinned LICENSE.md is the inventory starting point, not a completed binary licence audit. FLAC/Ogg decoding, web browser and curl support are disabled for this slice. The standalone uses audio_utils, which transitively compiles additional JUCE modules; that is not an implementation of M2 or a declaration that plugin SDK obligations have been audited.

Separating the portable engine reduces technical coupling but does not erase the licensing obligations of linked JUCE application/CLI artifacts. Before commercial distribution: select JUCE/product licence basis, collect exact notices for linked code, audit model/IR ownership and redistribution permissions, and perform Apple signing/notarization and platform entitlement review. Manufacturer names in the brief are engineering references, not product branding or endorsements.
