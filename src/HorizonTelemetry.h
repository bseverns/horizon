#pragma once

struct HorizonLimiterTelemetry {
  float env_db = 0; // signed gain dB, not positive reduction
  float peak_in = 0;
  float peak_out = 0;
};

// Audio-thread value snapshot. Adapters own cross-thread publication.
// Width/activity/gain are last-sample values; limiter peaks cover its last completed
// telemetry window (128 samples by default; Embedded supplies the platform block size).
struct HorizonTelemetry {
  float width = .6f;
  float transient = 0;
  float limiterGain = 1;
  float limiterGRdB = 0;
  HorizonLimiterTelemetry limiter;
  int latencySamples = 0;
};
