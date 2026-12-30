#pragma once

// Platform-independent target values. Engines clamp at the setter boundary.
enum class HorizonLimiterLinkMode { Linked, MidSide };

struct HorizonParameters {
  float width = 0.6f; // 0..1
  float dynWidth = 0.35f; // 0..1
  float transientSens = 0.5f; // 0..1
  float midTiltDbPerOct = 0.0f; // -6..6 nominal dB/oct
  float sideAirFreqHz = 10000.0f; // 4000..16000 Hz
  float sideAirGainDb = 2.0f; // -6..6 dB
  float lowAnchorHz = 100.0f; // 40..250 Hz
  float dirt = 0.1f; // 0..1
  float ceilingDb = -1.0f; // -12..-0.1 dBFS
  float limiterReleaseMs = 80.0f; // 20..200 ms
  float limiterLookaheadMs = 5.8f; // 1..8 ms
  float limiterTiltDbPerOct = 0.0f; // -3..3 nominal dB/oct
  float limiterMix = 0.7f; // 0..1
  float mix = 0.6f; // 0..1
  float outputTrimDb = 0.0f; // -12..6 dB
  HorizonLimiterLinkMode limiterLink = HorizonLimiterLinkMode::Linked;
  bool limiterBypass = false;
};
