# Plugin install + rescan field manual

This is the quick-and-dirty field sheet for dropping the Horizon plugins where your DAW can see them, force-rescanning when the host gets grumpy, and debugging the usual “why is nothing coming out?” questions. Keep it handy on sessions.

## No-compile path (grab prebuilt binaries)

If you do not want to build C++ locally:
- Open the repo's GitHub Actions tab and run/download artifacts from `JUCE CI`.
- Pick the bundle for your OS/CPU (for example `juce-macos-arm64-artefacts`).
- Extract it, then install `Horizon.vst3` with:
  ```bash
  tools/install_vst3.sh /path/to/Horizon.vst3
  ```
- System-wide install (admin path):
  ```bash
  tools/install_vst3.sh /path/to/Horizon.vst3 --system
  ```

## Logic Pro Audio Unit testing

Horizon builds an **AUv2 stereo audio effect**, not an instrument. Use the macOS
artifact matching your host architecture; Logic does not load VST3. The AU is
`AU/Horizon.component` inside the macOS CI archive.

1. Quit Logic. Copy `Horizon.component` to `~/Library/Audio/Plug-Ins/Components/`
   (create the directory if needed). Keep a backup before replacing an older build.
2. Run `auval -v aufx HzJc Horz -strict`. Success ends with
   `AU VALIDATION SUCCEEDED.`; `auval -a` only lists components and is not validation.
3. Start Logic. On a **stereo** audio channel, choose **Audio FX → Audio Units →
   BSSoundStudio → Horizon → Stereo**. If absent, use Logic's **Settings → Plug-in
   Manager**, select Horizon, and choose **Reset & Rescan Selection**. Do not delete
   all AU caches as a first step.
4. With your own audio at a low monitoring level, check audio passes, move Width,
   Dyn Width and Mix, and verify host bypass and automation. Save a small test
   project, quit/reopen it, and confirm settings and automation restore. Compare
   a bounce with the same settings in your VST3 host, accounting for latency.

Strict `auval`, signature verification and the shared parameter/state CTest passed
for the local **arm64 Release** build. Logic playback, editor interaction and Logic
project recall still require this DAW test; validator success does not prove them.
The component is ad-hoc signed for local testing, not Developer ID signed or
notarized for public distribution. For another Mac, use a matching architecture;
Intel/Rosetta and universal builds have not been validated in this local pass.
Build commands are in [`plugins/README.md`](plugins/README.md#audio-unit-for-logic-pro-macos).
To uninstall this per-user test build, quit the host and remove only
`~/Library/Audio/Plug-Ins/Components/Horizon.component`.

## Where to drop the binaries

- **macOS**
  - VST3: `/Library/Audio/Plug-Ins/VST3`
  - Audio Units (AU): `~/Library/Audio/Plug-Ins/Components` (per-user, no admin) or `/Library/Audio/Plug-Ins/Components` (system-wide)
  - AAX (Pro Tools): `/Library/Application Support/Avid/Audio/Plug-Ins`
- **Windows**
  - VST3: `C:\Program Files\Common Files\VST3`
  - AAX: `C:\Program Files\Common Files\Avid\Audio\Plug-Ins`
- **Linux**
  - VST3: `/usr/lib/vst3` (system) or `~/.vst3` (per-user)

> Pro tip: if you keep portable builds on a USB stick, mirror this layout so you can drag-drop without thinking.

## How to force a rescan (host-by-host)

- **Ableton Live**: Preferences → Plug-Ins → toggle “Use VST3 Plug-In System Folders” off/on, then hit “Rescan” or hold *Cmd/Ctrl* when launching to trigger a full scan.
- **Reaper**: Options → Preferences → Plug-ins → VST → “Clear cache/re-scan” (or “Re-scan” if you just moved files around). Make sure the VST paths include the folders above.
- **Logic Pro**: AU only. Follow [the AU test procedure](#logic-pro-audio-unit-testing); validate with `auval -v aufx HzJc Horz -strict`, then use Plug-in Manager to rescan if needed.
- **Bitwig**: Settings → Locations → Plug-ins → hit “Rescan” under VST3. If you run sandboxed plug-ins, watch the bottom status bar for validation errors.
- **Pro Tools**: Put the AAX in `Avid/Audio/Plug-Ins` and trash `InstalledAAXPlugins` from `~/Library/Preferences/Avid/Pro Tools/` (macOS) or `%AppData%\Avid\Pro Tools\` (Windows) to force a rebuild.

If the plugin still hides, confirm you’re on a build that matches the host architecture (ARM vs x86) and that the host is scanning VST3/AU/AAX, not just VST2.

## Troubleshooting the usual suspects

### “Why is there no sound?”
- Verify the plugin is inserted on an *audio* track (or instrument return) and that the track is not muted or routed to nowhere.
- Check the plugin input meters. If they’re flat, the host isn’t feeding us; check the track’s input selector and monitoring mode.
- Bypass the plugin. If audio returns, check Mix/Output in the plugin: set Mix to 100%, Output to unity, and disable any safety mute/limiter you might have toggled.
- On macOS, confirm the plugin passed AU validation (`auval -v aufx HzJc Horz -strict`). On Windows, make sure the VC runtime that shipped with the build is installed.

### “Why did my stereo go mono?”
- Insert on a stereo track and confirm the host actually delivers two channels (some DAWs default to mono unless you pick a stereo input).
- If you’re mid/side encoding before Horizon, make sure you decode after; otherwise the mix will sound like a collapsed mono sum.
- Disable any “Mono” or “Dual Mono” mode the host might have forced (Logic’s channel strip and Pro Tools’ multi-mono inserts can do this).
- Check the plugin preset: if you cranked Width/Dyn Width to zero, you intentionally collapsed the stage—dial them back up.

### “Why is there latency?”
- The limiter and safety lookahead add a few milliseconds. Hosts that report plugin delay compensation (PDC) should auto-align; if they don’t, bump the track by the reported number of samples.
- Large host buffers (1024+ samples) will make the plugin feel laggy on live inputs. Drop the buffer to 64–256 for tracking, then raise it for mixdown.
- If you hear phasing, make sure you’re not monitoring both the dry input and the plugin return simultaneously (disable direct monitoring or mute the input channel).

### “It still feels off”
- Swap USB cables/audio interfaces before you burn time—clocking and driver issues masquerade as plugin problems.
- Make a quick before/after bounce to confirm the plugin is actually in the path and doing what you think. If the files null, you might be hearing placebo.

Keep this page rough and actionable: the goal is to get sound out of the monitors, fast.
