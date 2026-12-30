// Deterministic pre-refactor snapshots of BOTH production entry points.
// No WAV assets or test-only DSP implementation are used here.
#include "Horizon.h"
#include "host/HostHorizonProcessor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <string>

static std::vector<float> captured[2];
void horizon_host_transmit(audio_block_t* b, uint32_t channel, AudioStream*) {
  for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i)
    captured[channel].push_back(static_cast<float>(b->data[i]));
}
struct Embedded : AudioHorizon {
  void feed(audio_block_t* l, audio_block_t* r) { setInput(0, l); setInput(1, r); update(); }
};
static void require(bool ok, const char* msg) {
  if (!ok) { std::fprintf(stderr, "%s\n", msg); std::exit(1); }
}
// Integer patterns are independent of the platform's trigonometric library.
static void signal(int kind, int i, float& l, float& r) {
  float saw = (static_cast<int>((static_cast<unsigned>(i) * 7919u) % 32749u) - 16374) / 16384.0f;
  l = r = 0;
  if (kind == 1) { l = i == 0 ? 0.8f : 0; r = i == 17 ? -0.7f : 0; }
  if (kind == 2) { l = saw * 0.65f; r = ((i % 113) - 56) / 90.0f; }
  if (kind == 3) l = r = i % 64 < 32 ? 0.7f : -0.7f;
  if (kind == 4) { l = i % 64 < 32 ? 0.7f : -0.7f; r = -l; }
  if (kind == 5) { l = r = i < 512 ? 0.95f : 0.0f; }
  if (kind == 6) { l = (i % 2048 < 1024 ? 0.6f : -0.6f); r = -l; }
  if (kind >= 7) { l = 1.9f * saw; r = i % 79 < 39 ? 1.4f : -1.4f; }
}
template<class P> static void controls(P& p, int kind, bool automate) {
  if (kind == 4) { p.setWidth(0); p.setDynWidth(0.8f); p.setMix(1); }
  if (kind == 6) { p.setLowAnchor(250); p.setDirt(0); p.setMix(1); }
  if (kind == 7 || kind == 8) {
    p.setCeiling(-9); p.setLimiterMix(kind == 7 ? 1 : 0); p.setMix(1); p.setDirt(0); p.setOutputTrim(6);
  }
  if (kind == 9 && automate) {
    p.setWidth(0.1f); p.setDynWidth(1); p.setTransientSens(1); p.setMidTilt(-6);
    p.setSideAir(16000, 6); p.setLowAnchor(40); p.setDirt(0.9f);
    p.setCeiling(-12); p.setLimiterReleaseMs(20); p.setLimiterLookaheadMs(1);
    p.setLimiterDetectorTilt(3); p.setLimiterLinkMode(LimiterLookahead::LinkMode::MidSide);
    p.setLimiterMix(0.2f); p.setLimiterBypass(true); p.setMix(0.3f); p.setOutputTrim(-12);
  }
}
static std::vector<float> host(int kind, double rate, int block) {
  HostHorizonProcessor p(rate, block);
  controls(p, kind, false);
  std::vector<float> result, l(block), r(block), ol(block), or_(block);
  for (int start = 0; start < 8192;) {
    if (start >= 4096) controls(p, kind, true);
    int n = std::min(block, 8192 - start);
    // Include a non-power-of-two final block and exercise runtime block-size updates.
    for (int i = 0; i < n; ++i) signal(kind, start+i, l[i], r[i]);
    p.processBlock(l.data(), r.data(), ol.data(), or_.data(), n, rate);
    for (int i = 0; i < n; ++i) { result.push_back(ol[i]); result.push_back(or_[i]); }
    result.push_back(p.getBlockWidth()); result.push_back(p.getBlockTransient());
    result.push_back(p.getLimiterGain());
    auto t = p.getLimiterTelemetry();
    result.push_back(t.env_db); result.push_back(t.peak_in); result.push_back(t.peak_out);
    result.push_back(p.getLimiterClipFlagAndClear() ? 1.0f : 0.0f);
    start += n;
  }
  return result;
}
static std::vector<float> embedded(int kind) {
  Embedded p;
  controls(p, kind, false);
  captured[0].clear(); captured[1].clear();
  std::vector<float> result;
  for (int start = 0; start < 8192; start += 128) {
    if (start >= 4096) controls(p, kind, true);
    auto* l = AudioStream::allocate(); auto* r = AudioStream::allocate();
    for (int i = 0; i < 128; ++i) {
      float a, b; signal(kind, start+i, a, b);
      l->data[i] = static_cast<int16_t>(std::max(-1.0f, std::min(1.0f, a))*32767);
      r->data[i] = static_cast<int16_t>(std::max(-1.0f, std::min(1.0f, b))*32767);
    }
    p.feed(l, r);
    for (int i = start; i < start+128; ++i) { result.push_back(captured[0][i]); result.push_back(captured[1][i]); }
    result.push_back(p.getBlockWidth()); result.push_back(p.getBlockTransient()); result.push_back(p.getLimiterGain());
    auto t = p.getLimiterTelemetry(); result.push_back(t.env_db); result.push_back(t.peak_in); result.push_back(t.peak_out);
    result.push_back(p.getLimiterClipFlagAndClear() ? 1.0f : 0.0f);
  }
  return result;
}
int main(int argc, char** argv) {
  bool record = argc == 2 && std::string(argv[1]) == "--record";
  std::fstream file(std::string(HORIZON_FIXTURE_DIR)+"/baseline.f32", std::ios::binary | (record ? std::ios::out | std::ios::trunc : std::ios::in));
  require(file.good(), "missing baseline fixture (record ONLY against original DSP)");
  float maxHost = 0, maxEmbedded = 0;
  size_t values = 0, cases = 0;
  auto check = [&](const std::vector<float>& output, bool isEmbedded) {
    ++cases;
    for (float v : output) {
      require(std::isfinite(v), "nonfinite output"); ++values;
      if (record) file.write(reinterpret_cast<const char*>(&v), sizeof(v));
      else {
        float expected = 0; file.read(reinterpret_cast<char*>(&expected), sizeof(expected));
        require(file.good(), "short baseline");
        float delta = std::fabs(v-expected);
        (isEmbedded ? maxEmbedded : maxHost) = std::max(isEmbedded ? maxEmbedded : maxHost, delta);
        // PCM16 results are integer floats; sub-LSB changes are not silently allowed.
        if (delta > (isEmbedded ? 2e-6f : 2e-6f)) {
          std::fprintf(stderr, "case %zu value %zu got %.9g expected %.9g delta %.9g\n", cases, values, v, expected, delta);
          return false;
        }
      }
    }
    return true;
  };
  for (double rate : {44100., 48000., 96000., 192000., 384000.})
    for (int block : {1, 127, 128, 512, 1024})
      for (int kind = 0; kind < 10; ++kind) require(check(host(kind, rate, block), false), "host regression");
  for (int kind = 0; kind < 10; ++kind) require(check(embedded(kind), true), "embedded regression");
  if (!record) require(file.peek() == std::char_traits<char>::eof(), "extra baseline data");
  std::printf("%zu cases, %zu values; max host delta %.9g, embedded %.9g%s\n", cases, values, maxHost, maxEmbedded, record ? " (RECORDED)" : "");
}
