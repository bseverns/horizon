# Horizon standalone 2027 — hardware/control/UI audit

## Scope and evidence boundary

For the DSP comparison, regression commands and measured tolerances, see [engineering reference](engineering-reference-2027.md).

Read-only audit of **MOARkNOBS-42 `92cda9e9d18e551978c081088648707fd14bc0fd`** (M) and **horizon `01370552792c02bb9f9c4c291aea4766930483ad`** (H), Read both `AGENTS.md` and M `CONTRIBUTING.md` first. All source reads used `git show <revision>:<path>`; concurrent Horizon working-tree refactors do not affect these citations. M was clean at entry. The research pass performed no builds, tests, flashing, fabrication edits, or repository writes; this report was subsequently retained in Horizon. Software validation is recorded separately in [the engineering reference](engineering-reference-2027.md). This report is a design proposal, not physical validation.

Citation notation below: **M:path:lines** and **H:path:lines** refer exclusively to those frozen revisions. Binary CAD citations identify SQLite document UUID and decoded JSONL records rather than misleading file line numbers.

**Recommendation:** reuse the MN42v4 *processor architecture*, not the MN42 controller carrier or firmware pin ownership. A separate Horizon carrier can provisionally fit the documented headers with no pin 24, no GPIO expander, and no matrix. However, the documented header interface is not reconciled to the checked-in CAD payload. Resolve that before routing or connecting hardware.

## 1. What is confirmed, configured, and missing

### Documented interface, not measured continuity

M `docs/reference/PinMap.md:32–43` describes an MN42v4 interface with two 2×8 headers:

| Header contact | Documented processor signal | Existing MN42 controller role |
|---|---|---|
| JCTRL1:1–2 | logical MCU 0,1 | MIDI RX/TX |
| JCTRL1:3–6 | 2–5 | row-mux select |
| JCTRL1:7 | 6 | addressable LED data |
| JCTRL1:8 | 7 | matrix/control common read |
| JCTRL1:9–12 | 8–11 | column-mux select |
| JCTRL1:13–14 | **NC** | logical 12/13 positions intentionally unconnected |
| JCTRL1:15–16 | 14,15 | EF1/2 |
| JCTRL2:1–2 | 16,17 | EF3/4 |
| JCTRL2:3–4 | 18,19 | SDA/SCL OLED |
| JCTRL2:5–6 | 20,21 | EF5/6 |
| JCTRL2:7–8 | 22,23 | row common/status LED |
| JCTRL2:9–16 | 3VDC, GND, TPWR, USB_D+, USB_D−, USB_VBUS_SENSE, GND, 3VDC | power/USB interface, **not spare GPIO** |

Those are *logical Teensy-style numbers*, not IMXRT1062 BGA ball numbers or interchangeable connector contact numbers. The processor owns MCU/boot/flash/clocks/regulation/programming and verified exported signal capabilities. The carrier owns its codec, analog front end, controls, display, protected MIDI interface, local power loads and wiring. MN42's LED/mux/envelope meanings are controller-carrier consumers, not permanent silicon functions.

**Important source conflict:** direct inspection of frozen `hardware/MN42v4.eprj2` found SQLite `documents` for `pwr/button/led`, `interface/midi/cntrl`, `envelope`, `brain`, and `moar_board`. The gzip/base64-decoded document payloads contain **no JCTRL1/JCTRL2, J_PWR, J_MIDI or USB_VBUS_SENSE names**. The `brain` document UUID `db2eb44442634faa986122a7b8be0dbf` instead contains integrated MCU/boot/flash/USB circuitry: U2 symbol `fc0872a3ac2e4a24b8bff5e9b4382366`, IC1 symbol `4f61ff12329943dbbe62ba2491ea6ee8`, U3 symbol `0d502a4858784ad79abfdb04e98a7867`, USB_UFP1, USB_DFP1, and MRC/MRR/mux nets. `MN42v4_edited_backup.eprj2` decoded document payloads also lacked those header names. This does not prove absent copper or select a CAD history snapshot; it proves the docs and inspected document records are not a verified module/carrier export. Do not silently treat either as an assembled module pinout.

Specific CAD anchors in that `brain` document: decoded record 1780 (`e6759`) assigns net MRC; record 1856 (`e6322`) assigns D24_A10 as a separately named net; record 1852 (`e7194`) names D23_A9; records 2035–2144 contain R156–R161, 220-ohm series EF connections and E1–E6; record 2151 names LEDPWR3. These are source observations, not continuity results or proof that D24 reaches a header. Do not infer pin availability from a label alone.

### Firmware is a different contract

M `firmware/src/Globals.cpp:29–53,112` configures LED 6, status LED 23 (D13 for V5), row common 22, row selects 2–5, column selects 8–11, **matrix input 24**, no 42-pot ADC path, no dedicated VREF ADC, MAIN/FP1/FP2 enabled; EF channels are A0–A3/A6–A7. M `firmware/src/MIDIHandler.cpp:36–40` uses Serial1 for ordinary DIN MIDI. `Hardware/IO.h` is only an injectable raw-read shim, not a portable board manifest.

M `docs/reference/PinMap.md:7–26` and `docs/hardware-test/BenchPinReconciliation.md:22–44` concern the older assembled Rev A correction: pin 7 is not ADC-capable; MRC needs isolation and a verified jumper to underside 24/A10 for three muxed analog controls. The explicit instruction is to stop if pin 24 is inaccessible. **The documented v4 headers do not export 24.** Consequently current MN42 pin-24 firmware cannot be assumed to work through the documented v4 header interface. Preserve this distinction rather than carrying its pin map into Horizon.

M `hardware/CurrentBuild.md:7–13,38–47,66–73` explicitly denies fabrication readiness and a verified fabrication bundle. Its August schematic/photo references do not certify the later named v4 module architecture.

## 2. Proposed Horizon carrier manifest — conditional, not existing wiring

Use H `HARDWARE.md:95–113` for the existing Teensy Audio/SGTL5000 logical audio assignment. Reserve **all five I2S signals including MCLK** first. The following allocation is a **new Horizon carrier reservation against the documented M header**, conditional on module pinmux, BGA mapping, connector orientation, voltage and continuity verification. Do not attach this carrier in parallel with the populated MN42 controller carrier.

| Horizon reservation | Logical pin(s) | Documented contact(s) | MN42 collision / condition |
|---|---|---|---|
| Hardware MIDI RX/TX | 0 / 1 | JCTRL1:1 / :2 | Reuse UART role; carrier must provide compliant isolated RX and suitable TX electrical circuit, not raw DIN wires |
| I2S TX → codec DIN | 7 | JCTRL1:8 | Replaces MN42 MRC digital common; no ADC use |
| I2S RX ← codec DOUT | 8 | JCTRL1:9 | Replaces column mux select |
| I2S LRCLK | 20 | JCTRL2:5 | Replaces EF5 path; no EF circuitry/load allowed |
| I2S BCLK | 21 | JCTRL2:6 | Replaces EF6 path |
| **I2S MCLK** | **23** | **JCTRL2:8** | **Replaces status LED; must not drive that LED/load** |
| Codec control + small display I2C | 18 SDA / 19 SCL | JCTRL2:3 / :4 | Shared bus only after address/pull-up/capacitance/voltage budget verification; display updates bounded outside audio |
| Space pot | 14/A0 | JCTRL1:15 | Replaces EF1; direct 0–3.3 V control input |
| Movement pot | 15/A1 | JCTRL1:16 | Replaces EF2 |
| Sensitivity pot | 16/A2 | JCTRL2:1 | Replaces EF3 |
| Dirt pot | 17/A3 | JCTRL2:2 | Replaces EF4 |
| Blend pot | 22/A8 | JCTRL2:7 | Replaces row-driver output; configure ADC, never row drive |
| Four buttons: Bypass, Safe, Previous, Next | 2,3,4,5 | JCTRL1:3–6 | Replaces row mux; proposed active-low pull-up/debounce |
| Encoder quadrature A/B | 9,10 | JCTRL1:10–11 | Replaces column mux; no encoder push assumed |
| Optional GR/clip indicator | 11 | JCTRL1:12 | Replaces column mux; resistor/driver budget required |
| Reserved unused | 6 | JCTRL1:7 | Do not inherit MN42 addressable LED load |
| Unavailable through current documented header | 12,13,24 | JCTRL1:13–14 are NC; 24 has **no documented contact** | Do not turn NC positions into assigned pins or claim 24 free |

All five controls can use documented exported ADC-capable positions: no mux is required. Use five linear pots referenced to clean 3.3 V/GND, wiper protection/filtering selected against the ADC acquisition impedance and measured noise. No bipolar audio, 5 V MIDI signal, or unknown envelope output goes into an ADC. Header power names do not establish source direction, rail current capacity or reverse-power protection: resolve TPWR/3VDC regulator ownership and power sequencing separately.

Display and metering use the shared I2C display, avoiding additional pins. A larger SPI display is **not** included; choose it only if the actual display bandwidth cannot meet the minimal view. A push encoder would need an extra input or deliberate reassignment of pin 6 after verification; the current proposal uses rotation plus the four buttons only.

Missing connections/design decisions before any PCB: reconciled processor/header schematic and contact orientation; MCU ball↔logical signal↔connector mapping and alternate-function checks; codec supply/reset/analog filtering and line-level input/output details; codec/display addresses and bus loading; MIDI isolation/protection/connector convention; audio clock signal integrity through connectors; power/USB sense voltage adaptation/backfeed protection and permitted current; mechanical panel/encoder/pot wiring; boot/program accessibility. No codec or physical control operation is established by the header table.

**Existing Horizon conflicts:** H `HARDWARE.md:148–177` proposes pots on 14,16,17,22,**24** and buttons on **0/1**. That collides with missing exported 24 and desired hardware MIDI. The new table supersedes those *proposed carrier allocations*, not repository code. H `HARDWARE.md:133–136,179–191` already admits the controls/debounce/LED drivers are unimplemented. H `src/main.cpp:43–66,68–137` only sets defaults and prints telemetry; it has no control scanner, preset service or MIDI routing.

## 3. Actual DSP/UI semantics at H baseline

The embedded and host chains agree in order: M/S encode → mid tilt/side air → transient detector + dynamic width → decode → **limiter → Dirt saturation → output trim → latency-aligned global dry/wet → final clamp** (H `src/Horizon.cpp:166–246`; `src/host/HostHorizonProcessor.cpp:258–329`). Existing UI/tooltips and CSV describe Dirt as pre-limiter, which is false at this baseline. Do not design final clipping feedback from that assumption.

| Performance label (proposed) | Existing parameter/API | Baseline meaning |
|---|---|---|
| Space | `width`, `setWidth`, 0..1 | Base width, not an independent measured stereo image |
| Movement | `dynWidth`, `setDynWidth`, 0..1 | Raises tail width and narrows activity-driven hits; NOT rate/LFO/time |
| Sensitivity | `transient`, `setTransientSens`, 0..1 | Lowers threshold of the outer envelope-based activity detector; NOT detector attack/release or transient boost |
| Dirt | `dirt`, `setDirt`, 0..1 | **Post-limiter** normalized tanh drive: amount zero bypasses; otherwise drive `1+9*amount` |
| Blend | `mix`, `setMix`, 0..1 | Global latency-aligned dry/wet; NOT limiter wet/dry (`limitMix`) |

H `src/DynWidth.cpp:53–77`: for smoothed base B, amount A and current activity T,

- available tail width `Wmax = min(1, B+A)`;
- narrow limit `Wmin = B*(1−0.9*A)`;
- instantaneous width coefficient `Wnow = Wmin*T + Wmax*(1−T)`;
- low-side content receives another factor **0.25**, not a brick-wall mono fold.

Therefore Space=0 can still produce width with Movement>0; Space=1 still narrows on hits. Do not label Space's zero “guaranteed mono” while Movement is active. No new width >1 capability is proposed.

H `src/TransientDetector.cpp:12–13,41–54` uses a 2 ms attack/80 ms release envelope, threshold `0.5−0.45*sensitivity`, activity clipped 0..1. It is level/envelope-derived, not an onset count or derivative detector. H `src/LimiterLookahead.cpp:76–78,155–164,241–259` has its **own** transient detector fixed initially at sensitivity 0.6; changing outer Sensitivity does not directly change that detector despite H `PluginEditor.cpp:71–72` claiming it steers limiter release. Indirect effects via changed width/audio are possible; do not promise a shared detector.

Limiter `getGRdB()` returns **negative** `20*log10(gain+epsilon)` (H `src/LimiterLookahead.cpp:212–219`); display positive reduction as `max(0,−value)`. Its clip flag is an internal wet ceiling clamp **before limiter mix, Dirt, trim and global blend**, not final-output clipping (same file `269–287`). Limiter latency is fixed to rounded 8 ms at the current sample rate while the detector tap changes for lookahead (`167–176,228–239`); do not present the lookahead knob as directly changing host latency. Dry compensation is already present.

The baseline JUCE layout is 880×520, dark slate, 3×5 grid of 15 sliders plus link selector and three numeric labels at 30 Hz (H `plugins/Source/PluginEditor.cpp:58,129–209`). APVTS IDs, ranges and defaults are authoritative for that plugin (`PluginProcessor.cpp:83–129`), not `docs/CONTROL_MAP.csv`: e.g. low anchor is **40–250 Hz**, not CSV 60–150; mid tilt default is 0, not CSV +0.5. Embedded `src/main.cpp:52–65` overrides several constructor/plugin defaults (Movement .4, Dirt .15, limiter mix .8, global mix .8). A standalone preset must deliberately select one default set rather than claim parity already exists.

## 4. Proposed control-state contract

Implement the smallest Horizon-owned state reducer/table, not MN42's complete controller/configuration stack. Reuse Horizon setters/smoothing and JUCE APVTS attachments; preserve existing IDs and saved plugin automation. MN42 already demonstrates filtered reads and remote pickup (M `firmware/src/PotentiometerManager.cpp:65–74,148–153,204–217`), but its mux topology and 7-bit routing are not a drop-in Horizon scanner.

For each parameter retain **calibrated physical position P**, **requested target R**, **accepted target E**, **source** (panel/MIDI/preset/UI/host), **pickup status and direction**, and **actual DSP-smoothed value S**. E is after validation/safety constraints; S is what the audio block currently uses. Do not call R or the knob pointer “effective” when smoothing/safety makes them differ. Publish coherent block snapshots of S and telemetry, and show both E and S where diagnostically useful.

- **Authority:** one accepted event stream, not five independently writing loops. Preset recall applies a whole validated snapshot at the next block boundary; it marks affected pots pending pickup. Absolute MIDI/UI/host changes replace that parameter's target and re-arm panel pickup. A pot only acquires authority on genuine movement and pickup, never on periodic ADC refresh. Resolve simultaneous events in a documented stable order (preset snapshot, then timestamp/sequence-ordered edits); the later accepted event wins. Plugin host automation remains host-owned; do not let a connected panel continuously overwrite automation.
- **Pickup:** compare consecutive filtered, calibrated P values against the current accepted target in normalized parameter space. Acquire on crossing or within a noise-derived tolerance; crossing must work in either direction even if a fast movement skips the tolerance band. Seed filters from the first real sample, not zero. After recall, boot restore, remote change or safety constraint change, keep showing target and up/down arrow until acquisition. Do not let idle ADC noise cause a jump.
- **Calibration:** per-unit/per-pot endpoint min/max, polarity and measured idle-noise band; optional simple midpoint correction only when measured nonlinearity warrants it. Reject inverted/too-small spans, clamp normalized readings and expose fault/uncalibrated state. Begin with measured filtering/hysteresis and bounded control scan cadence; retain existing audio smoothing. Do not copy MN42's 0..1023 scale or RC settle delays as universal ADC facts.
- **Persistence:** preset stores musical targets, not current knob positions, transient telemetry or temporary authority. Store hardware calibration separately. Recall validates version, finite values and existing ranges before atomically accepting; bad preset leaves current sound intact. No flash writes from ADC scans/audio; explicit Save confirmation only, with retained old state on failure. Encoder turns browse without recall; a deliberate button confirmation recalls. Previous/Next select, encoder changes focused advanced value; use an explicit on-screen mode and button confirmation rather than hidden long-press combinations.
- **Buttons:** Bypass is a runtime overlay that smoothly forces global Blend to zero while preserving the requested Blend; leaving bypass returns to the latest accepted target. This is processed, latency-aligned dry, **not relay/true bypass**. Safe is a visible proposed policy overlay, not an existing safety guarantee: initially constrain Movement/Dirt/positive trim conservatively and make the exact clamps visible; decide their values from measured listening/level tests. Safety does not promise final ceiling compliance; bypass/dry path, limiter mix and post-limiter stages matter. Safe-off must not silently snap to an extreme saved value: show pending restore/confirm or smooth the explicit restoration.
- **MIDI:** add a Horizon-owned, explicit channel + parameter identity map; CC 0..127 maps to existing normalized range, with source/channel filtering and validation. Program Change recalls only known presets when enabled. Use opt-in learn rather than borrowing MN42/SeedBox CC semantics. DIN/USB duplicate/echo suppression must avoid a feedback loop; feedback carries accepted values, not raw ADC jitter. Baseline JUCE accepts/produces no MIDI and ignores its MidiBuffer (H `PluginProcessor.h:25–34`; `.cpp:49–50`); hardware MIDI and plugin MIDI are **new work**, not confirmed behavior.

Panel display minimum: preset name + modified marker, focused parameter E/S/value units, physical pickup arrow/ghost marker, source badge, bypass/Safe state, fault state. A stopped/missing telemetry stream says “stale”, not frozen-looking live data. The same labels and parameter ranges should be used in JUCE and on-device; share semantics, not an unnecessary cross-platform drawing framework.

## 5. Performance JUCE specification — rearrange, do not reskin

Keep existing background, slider widgets, tooltip mechanism, APVTS attachments, keyboard access and 30 Hz UI timer. Make the **first five-column row Space / Movement / Sensitivity / Dirt / Blend**, simply relabeling and reordering those existing controls. Keep a compact always-visible shared meter strip directly below. Put Tilt, Air Frequency/Gain, Low Anchor and Output Trim in the next setup row; place limiter Ceiling/Release/Lookahead/Detector Tilt/Limit Mix + Link in the remaining setup area or a single clearly labeled foldout. Preserve every existing parameter and host ID; do not invent macro parameters for these labels. Give numerical entry, focus order, units and descriptions equal status to visual gestures; state cannot depend on color alone.

Shared visualization contract (new display behavior):

1. **Width lane:** a single 0..1 horizontal scale; hollow extent/outline for available width Wmax, optional inner tick Wmin, solid moving marker for instantaneous Wnow, separate small base-target tick. Compute bounds from **DSP-smoothed** B/A in the same snapshot as Wnow, not unsmoothed UI targets. Label “width coefficient”; this is not correlation, spatial localization, loudness or audible width measurement. In dry/bypass, indicate “wet path” rather than implying output spatial change.
2. **Activity lane:** outer detector activity 0..1 with a short history/decay trace; Sensitivity moves a visible threshold/help readout, not a fake transient event counter. State explicitly that limiter release uses a separate detector.
3. **GR lane:** positive dB reduction with existing −1/−2/−3/−4/−6/−8/−10/−12 dB thresholds translated to positive display magnitude, plus precise numeric value. Label “limiter envelope GR”; partial limiter mix/global blend means it is not total-output attenuation. This lane is not the negative-gain plot currently called Limiter.
4. **Final output lane:** post-Dirt/post-trim/post-blend L/R peak dBFS and sticky **FINAL CLIP** indicator based on pre-final-clamp samples exceeding ±1, accompanied by a distinct “limiter ceiling clamp” indicator if retained. Final clip is **missing baseline telemetry**, not derivable from the current limiter flag. Neither is a true-peak/inter-sample or analog codec clipping meter. Publish final clip event accumulation across audio blocks until consumed; hold it visibly (e.g. one second) and allow clear without racing a new event.

Existing width/activity telemetry holds the **last processed sample**, not a block average/peak (H `src/Horizon.cpp:217–222`, host `310–315`). It can support a current marker but not a claimed block maximum/history without explicit accumulation. Existing plugin clipping stores a bool each audio block (`PluginProcessor.cpp:65–68`) and UI polls it at 30 Hz; a later false can erase a short event before display. A sticky event latch and coherent fixed-size telemetry snapshot are the minimum additions. No allocation, logging, I2C, display rendering, filesystem, locks or preset parsing in the audio callback. Use bounded publication to UI/control tasks; do not add an oscilloscope subsystem to solve four meters.

## 6. Smallest next physical experiment

**First bench task: unpowered interface continuity/identity reconciliation, not a Horizon firmware flash.** Use the actual candidate processor module plus an unpopulated/breakout harness, disconnected from MN42 controller loads. Record module markings/revision and oriented connector photos. With all power/USB removed, verify the documented contacts for 7,8,18,19,20,21,23,0,1 and the five ADC reservations against the actual module's authoritative schematic/test points; check shorts and whether MCLK 23 is loaded by a status LED. Explicitly record 24 as absent/unresolved, never the convenient fifth pot. If the candidate hardware does not have the documented headers, stop and correct the interface record before energizing anything. Do not cut traces or alter MN42.

That smallest experiment decides whether this common-module proposal is physically connectable. Its receipt should include revision/serial, meter method, each contact/result, photos and unresolved mappings; it is **not audio validation**. Once it passes, a separate current-limited module + SGTL5000 breakout passthrough test can observe MCLK/BCLK/LRCLK and known test-signal I/O before adding one calibrated pot. Do not combine full controls/MIDI/display or full DSP benchmarking into the first experiment.

## 7. Verification receipt and unresolved boundary

Performed: frozen tree enumeration; guideline and hardware/firmware/UI/DSP reads; git-pinned search for header/module references; stdlib in-memory SQLite deserialization and gzip/base64 decoding of the two MN42v4 CAD document sets. No repository CAD file was opened writable or changed. Initial ZIP probe failed because `.eprj2` is SQLite; subsequent in-memory decoding succeeded. No software tests, UI render, electrical measurements or audio performance tests were run.

Final read-only check: report written and verified (23,462 bytes before this receipt addition); proposed assigned GPIO list has 21 unique entries, excludes 12/13/24, and leaves pin 6 reserved. MN42 remained clean. Horizon HEAD advanced concurrently to `63e2dc5e5a85ac8ef1fa8c2cd12a7d8710328529`; this report intentionally continues to cite only the requested H baseline, not that new revision.

Unverified: which physical module/export matches the header prose; CAD history/current-export reconciliation; BGA pinmux/continuity; power/USB protection/current; codec clocking/audio noise/latency/headroom; five-pot noise/pickup/calibration behavior; MIDI interoperability; actual JUCE layout readability/accessibility at size; coherent/sticky/final-output telemetry implementation; standalone persistence/recall and Safe policy; CPU budget with display and MIDI load. None of these are promoted to completed or physically validated work.