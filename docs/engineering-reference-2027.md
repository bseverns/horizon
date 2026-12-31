# Horizon engineering reference — phases 1–3

## Evidence boundary

Baseline: `01370552792c02bb9f9c4c291aea4766930483ad`. Source inspection and
native execution below are **confirmed**; physical Teensy timing, analog I/O,
and DAW session round trips remain **unverified** unless explicitly recorded.
No fabrication files or sibling projects are part of this change.

## Phase 1: characterized before DSP edits

`tests/characterize.cpp` calls the actual `HostHorizonProcessor` and
`AudioHorizon::update()` (existing AudioStream shim), not a duplicate DSP chain.
The immutable `tests/fixtures/baseline.f32.gz` was captured against the baseline
production sources before refactoring. It expands losslessly into the build
directory. Order: host rate 44100/48000/96000/192000/384000, block
1/127/128/512/1024, signal 0–9; then embedded signals 0–9 at 44100/128.
Each signal runs 8192 frames; each block stores interleaved output then width,
transient, limiter gain, limiter env dB/input peak/output peak, cleared clip flag.
PCM16 outputs are stored as integer-valued floats. Signal definitions are integer
patterns (silence, staggered impulses, stereo decorrelated, correlated,
anti-correlated with width=0/dyn=0.8, sustained hit/decay, slow anti-phase bass,
hot fully limited, hot limiter-dry, automated everything with bypass/link change).
Automation begins at the first block boundary at or after frame 4096.

Measured original repeat: **260 cases, 7,185,070 values, zero delta**. Acceptance
is absolute 2e-6 for float DSP/telemetry; integer-valued PCM samples therefore
must remain exact. This is a regression bound, not a claim of cross-compiler
bitwise identity. Record mode is for historical capture only, not a way to
make changed DSP pass. Missing, short, or extra fixture data fails the check.

Commands before DSP changes:

- `cmake -S . -B cmake-build/audit -DHORIZON_BUILD_CLI=ON -DHORIZON_BUILD_PORTAUDIO_DEMO=ON`
- `cmake --build cmake-build/audit -j 6`
- `cmake-build/audit/horizon_characterize --record` (historical capture only)
- `ctest --test-dir cmake-build/audit --output-on-failure`: 1/1 passed.
- `pio test -e native_dsp`: 24/24 passed.

CMake could not discover libsndfile or PortAudio; optional application targets
were skipped, not compiled. Existing AudioStream test shim warns that its
transmit function address is always non-null. These are not DSP failures.

## Phase 2: shared host engine and value contracts

Extracted the existing host implementation into `HorizonEngine`, retaining the
historical `HostHorizonProcessor` public class as a thin source adapter. Added
plain `HorizonParameters` and `HorizonTelemetry` values; the engine applies the
same existing setter clamps. Limiter link/telemetry names remain source aliases
to platform-independent types. Limiter no longer includes Audio/Arduino headers;
its default rate and telemetry cadence can be supplied by an adapter. AudioHorizon
explicitly supplies its platform Audio constants, preserving the embedded limiter
rate even when that differs from the other blocks' historical 44100 default.

`tests/engine_contract.cpp` was compiled first and failed because the new API did
not exist, then passed after extraction. CTest 2/2 and Unity 24/24 passed.
Original production fixtures remain unchanged. Shared DSP equations/order and
plugin parameter/state layout were not changed.

## Phase 3: embedded adapter correspondence

Replaced AudioHorizon's duplicate DSP ownership/loop with one shared engine in
explicit Embedded compatibility mode. AudioStream receives/releases/transmits,
fixed-pool allocation and exact PCM16 conversion remain in the adapter; two
fixed stack buffers (1024 bytes at 128 frames) replace inline int16 processing.
No heap, lock, I/O or container growth was introduced on the production path.
The compatibility API adds plain setParameters/getParameters/getTelemetry while
retaining all historical setters and getters.

Extended the native contract first (failed on missing AudioHorizon value API),
then implemented the adapter. 100 automated blocks compare actual AudioStream
PCM output exactly with the Embedded engine fed identical quantized input,
including -32768; width/activity also correspond exactly. CTest 2/2, original
260-case fixture comparison **zero host and embedded delta**, and Unity 24/24
passed. All four `pio run` main/scope × Teensy40/41 builds compiled and linked
successfully. Physical runtime, CPU margin and stack high-water remain unverified.
Plugin VST3 and Standalone compiled successfully with JUCE 8.0.0 on macOS arm64;
shared-code processor/session runtime checks passed (details below).

## Source audit / compatibility contract

### Processing order (both production wrappers)

Input → 0.5 sum/difference M/S → mid TiltEQ / side AirEQ → detector on
`0.5*(abs(mid)+abs(side))` → dynamic width / low anchor → M/S decode →
lookahead limiter → **post-limiter** dirt saturation → wet-only output trim →
aligned global dry/wet blend → output clamp/conversion.

Dynamic width is intentionally NOT `base * dynamic`: sustain width is
`min(base+dyn,1)` and transient width is `base*(1-0.9*dyn)`, interpolated by
activity. Low side is scaled by a further 0.25. Thus width=0 with dyn>0 is
**not mono** on tails; low anchor is **not a brick-wall mono crossover**.
Do not rewrite those equations to satisfy UI prose or a test.

### Parameters / plugin identity

| API target | Plugin ID | Range / units | DSP and plugin default |
|---|---|---|---|
| width | width | 0..1 | .6 |
| dynamic amount | dynWidth | 0..1 | .35 |
| sensitivity | transient | 0..1 | .5 |
| mid tilt | midTilt | -6..6 nominal dB/oct | 0 |
| air frequency | airFreq | 4000..16000 Hz | 10000 |
| air gain | airGain | -6..6 dB | 2 |
| anchor | lowAnchor | 40..250 Hz | 100 |
| dirt | dirt | 0..1 | .1 |
| ceiling | limitCeiling | -12..-.1 dBFS | -1 |
| release | limitRelease | 20..200 ms | 80 |
| lookahead | limitLook | 1..8 ms | 5.8 |
| detector tilt | limitTilt | -3..3 nominal dB/oct | 0 |
| limiter mix | limitMix | 0..1 | .7 |
| link | limitLink | Linked=0 / MidSide=1 | Linked |
| limiter bypass | none | bool | false |
| global mix | mix | 0..1 | .6 |
| wet trim | outTrim | -12..6 dB | 0 |

Plugin parameter order, IDs, ranges, skew/intervals, defaults, and
`HORIZON_STATE` XML/ValueTree serialization are a saved-session contract.
Air frequency uses interval .001/skew .35; anchor .01/skew .4. No host preset
program bank: one unnamed program; parameters persist in the ValueTree.

Host smoothers are reset to defaults at construction, to targets at prepare;
35 ms for DSP controls, 28 ms for mix/trim, once per callback using actual
frame count. SetMix before first processing seeds immediately. Embedded
smoothers instead seed on first use, alpha .08 (.1 mix/trim) per 128-frame
block. These startup and automation differences are **intentional compatibility
modes**, not errors to normalize. Alpha is the fraction moved toward target
(the old ParamSmoother comment had its direction backwards).

### Rates, blocks, latency and constraints

Host propagates rate to width/detector/tone/limiter; invalid rates keep the prior
valid rate, maximum 384 kHz; positive tiny rates are accepted but are not a
musical bandwidth guarantee. Callback block changes update smoothing without
resetting audio state. Prepare clears delay/filter state even for identical
formats. Embedded uses DSP defaults (44100 Hz) and compile-time Audio constants.
The real platform Audio constant must be checked before assuming equivalence
to the native stub. Limiter detector tilt filters historically retain 44100 Hz
coefficients even at other host rates; preserve and flag, do not silently fix.

Limiter delay is fixed `round(8ms*rate)` (1..4095); lookahead moves only the
detector tap. Global dry uses matching delay, even at mix=0 and bypass.
Limiter internal mix blends delayed raw and safety-limited signal. Its safety
saturator (.05) plus hard ceiling precede limiter mix/bypass. Consequently
limiter ceiling is **not a final output ceiling**: partial limiter mix, bypass,
post-limiter dirt, trim, and global dry can all exceed it. Final host bound is
[-1,1]; embedded multiplies by 32767, clamps ±32767, truncates to int16.
Input int16 uses /32768 (asymmetric endpoint deliberately preserved).

### Telemetry, startup, callers

Width/activity/gain are last-sample values, not peaks/averages. Limiter telemetry
is finalized every `AUDIO_BLOCK_SAMPLES` (normally 128), independent of host
callback boundaries; may describe an earlier complete window. GR is signed
20*log10(gain), nonpositive. Clip flag describes limiter's internal hard guard,
not later saturation/trim/final clipping. Plugin publishes separate atomics;
these do not constitute one coherent cross-thread snapshot, and one-block clip
indications can be missed by its 30 Hz editor. Embedded getters are plain
foreground/ISR observations, not a thread-safe publication API.

`main.cpp` setup differs from defaults: dyn=.4, dirt=.15, look=5, limiter mix=.8,
global mix=.8. Scope uses one timer reset at >100 ms before a >500 ms branch,
so limiter detail printing there is starved. Keep this separate from DSP.
Host CLI presets set a subset of targets before the first block (host glides
from defaults except mix); PortAudio prepares then sets targets, same glide.
Existing test-only `HostProcessor` is a third, wet-only rendering chain fixed
to DSP defaults and is not evidence of host/embedded parity.

Call sites traced: plugin processor/editor; CLI and PortAudio apps; firmware
main; example sketches; native Unity suite, offline process_wav AudioStream
adapter and HostProcessor render utility. Engine extraction must retain every
existing setter/getter signature used by these callers.

### Shared blocks reviewed

MSMatrix is exactly invertible sum/difference absent FP rounding. TiltEQ is a
one-pole split at 1 kHz with symmetric ±tilt shelves, not a calibrated dB/oct
slope. AirEQ is a one-pole split (not bell); both compute coefficients from
rate. TransientDetector is an amplitude envelope with 2ms attack/80ms release
and threshold .5-.45*sens, not onset detection; sustained loud signals remain
active. SoftSaturation uses `tanh(x*drive)/tanh(drive)`, `drive=1+9*amount`, with bypass only at
amount<=.0001. ParamSmoother first-use seeding differs from reset. Limiter uses
instantaneous gain attack, transient-adaptive release, .05 safety saturation,
ceiling clamp, internal dry/wet, 5ms bypass crossfade, fixed 4096-sample storage.
No dynamic containers/locks/I/O exist in production DSP callbacks. PJRC
`allocate()` is its existing fixed audio-block pool, not heap allocation;
the host shim uses heap only for testing. Review found the existing plugin callback
could allocate via channel-repair `setSize()`. The inherited contract test reproduced
this (`callback resized unsupported mono buffer`); it now passes with a minimal
non-stereo clear-and-return guard. Valid stereo processing and parameter/state
serialization are unchanged. 0-, 1-, and 3-channel buffers are checked without
resizing; supported bus negotiation remains stereo-in/stereo-out only.

### Final verification / exact proof boundary

From the repository root:

```sh
cmake --build cmake-build/audit -j 6
ctest --test-dir cmake-build/audit -V
pio test -e native_dsp
cmake -S plugins -B plugins/build/audit -DJUCE_COPY_PLUGIN_AFTER_BUILD=OFF
cmake --build plugins/build/audit -j 6
ctest --test-dir plugins/build/audit -V
```

Confirmed locally: native CTest **2/2**, Unity **24/24**, plugin CTest **1/1**;
fixture comparison **260 cases / 7,185,070 values, max host delta 0, embedded 0**.
Plugin targets `HorizonJuce_VST3`, `HorizonJuce_Standalone`, and
`horizon_plugin_contract` compiled and linked. Copy-after-build is optional (default
ON, explicitly OFF for this audit so no installed plugin is overwritten).
JUCE's build attempts ad-hoc re-signing before generating `moduleinfo.json`.
An initial independent `codesign --verify --strict` failed with
`a sealed resource is missing or invalid`. After the subsequent incremental
rebuild, the same check **passed** (`valid on disk`, `satisfies its Designated
Requirement`). The final local VST3 signature is verified; clean-build signing reproducibility,
notarization, distribution approval and DAW loading are not established by this
incremental result. No signing/package-order source changes were made.
Existing JUCE/CMake policy, deprecated Font, ignored splash flag, upstream
HarfBuzz/VST3 SDK warnings and the native AudioStream shim warning remain.

`tests/plugin_contract.cpp` checks all 16 IDs/order/defaults, exact range endpoints,
interval/skew, link-choice labels, `HORIZON_STATE` / `PARAM` XML shape, and all-target
nondefault binary state save/restore. A second save/restore pair compares actual
processor samples exactly; the processor/engine comparison allows absolute 2e-6.
Both run at least 30 callbacks and latency+4096 frames per rate/block pair, with
an assertion that nonzero output was observed (so tiny blocks cannot pass on
startup silence alone), across **44100, 48000, 96000, 192000,
384000 Hz × 1, 127, 128, 512, 1024 frames**. Bus metadata is set as a host would,
and reported latency must equal the engine. These are tested formats, not a claim
that every rate/block up to a ceiling or every DAW is certified. Embedded fixture
and adapter correspondence use **44100 Hz / 128 frames** in the native shim;
four Teensy main/scope × 4.0/4.1 builds passed in the preceding phase.

The native CI job now builds/runs both CMake tests in addition to Unity. The JUCE
CI job builds/runs the plugin CTest before packaging. These workflow changes are
**configured** for Linux/Windows/macOS; only local macOS execution is **confirmed**.
`BUILD_TESTING=OFF` explicitly opts out in either CMake project.

Realtime evidence is **source inspection** of the production callback call graph,
not allocator instrumentation, a hard deadline proof, or a device stress test:
fixed engine/limiter/dry storage, fixed embedded stack buffers, no callback resize,
no I/O/logging/locks/container growth. JUCE 8 parameter lookup uses non-owning
`StringRef` with a transparent immutable-map comparator, and reads atomics; it does
not construct owning strings or take ValueTree locks. State copy/restore, editor
construction, preparation and test harness allocations are outside this callback
claim. Cross-thread target/telemetry publication remains as described above;
source inspection does not establish coherent snapshots or arbitrary-platform
atomic lock-freedom. Physical ISR stack headroom, worst-case CPU time, hardware
sound, editor interaction, live audio-device behavior and real DAW saved-session
migration remain **unverified**. No sound equations or fixture bytes were altered
to obtain these results.

Hardware/control proposals and the physical verification checklist live in the
separate [hardware/UI report](hardware-ui-2027.md); they do not imply a built carrier
or newly implemented firmware/UI controls.
