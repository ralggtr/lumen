# ADR-002 — JUCE integration strategy

Status: prototype accepted; strict device real-time acceptance outstanding, 2026-12-29.

Use pinned JUCE for the native M1 interface, Core Audio selection, permissions and WAV I/O. A full Vue/WebView stack would delay audio validation and add a second runtime. Native controls implement only functional M1 features and the written color direction.

The engine remains JUCE-free. A future frontend can replace controls while keeping stable parameter IDs and request-based resource preparation. No plugin targets are built. The WAV adapter is reused by the CLI.

Inspection found blocking locks in JUCE's manager and Core Audio callbacks. Do not confuse the safety of our resource lifetime protocol with a no-blocking guarantee for the device backend. M1 acceptance remains open until a narrowly scoped device adapter or reviewed upstream solution meets that constraint. A large unreviewed JUCE fork or blanket try-lock substitution was rejected because teardown/buffer semantics need hardware tests.

JUCE is dual AGPL/commercial; source modularity does not eliminate linked-product obligations. See THIRD_PARTY_LICENSES before distribution.
