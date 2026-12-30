#include "HorizonEngine.h"
#include "HorizonParameters.h"
#include "HorizonTelemetry.h"
#include "host/HostHorizonProcessor.h"
#include "Horizon.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

static int16_t pcm[2][128];
void horizon_host_transmit(audio_block_t* b, uint32_t channel, AudioStream*) {
  for (int i=0; i<128; ++i) pcm[channel][i] = b->data[i];
}
struct Embedded : AudioHorizon {
  void feed(audio_block_t* l, audio_block_t* r) { setInput(0,l); setInput(1,r); update(); }
};
static void check(bool ok) { if (!ok) std::abort(); }
int main() {
  static_assert(std::is_trivially_copyable<HorizonParameters>::value, "plain parameters");
  static_assert(std::is_trivially_copyable<HorizonTelemetry>::value, "plain telemetry");
  HorizonParameters params;
  check(params.width == .6f && params.dynWidth == .35f && params.mix == .6f);
  for (double rate : {44100., 48000., 96000., 192000., 384000.}) {
    HorizonEngine engine(rate, 128);
    HostHorizonProcessor host(rate, 128);
    params.width = .2f; params.dirt = .4f; params.mix = .8f;
    engine.setParameters(params);
    host.setParameters(params);
    for (int block = 0; block < 40; ++block) {
      float l[128], r[128], a[128], b[128], c[128], d[128];
      for (int i = 0; i < 128; ++i) { l[i] = (i%31-15)*.04f; r[i] = -l[i]; }
      engine.processBlock(l,r,a,b,128,rate);
      host.processBlock(l,r,c,d,128,rate);
      for (int i = 0; i < 128; ++i) check(a[i] == c[i] && b[i] == d[i]);
      auto t = engine.getTelemetry();
      check(t.width == engine.getBlockWidth() && t.transient == engine.getBlockTransient());
      check(t.limiterGain == engine.getLimiterGain());
      check(t.latencySamples == engine.getLatencySamples());
    }
  }
  HorizonEngine legacy(44100.,128,HorizonEngine::Compatibility::Embedded);
  params = HorizonParameters{}; params.width = 0; params.dynWidth = 0;
  legacy.setParameters(params);
  float z[128]{}, a[128], b[128];
  legacy.processBlock(z,z,a,b,128,44100.);
  check(legacy.getBlockWidth() == 0); // first-use seeding, not host-default glide
  legacy.setWidth(1);
  legacy.processBlock(z,z,a,b,128,44100.);
  check(std::fabs(legacy.getBlockWidth()-.08f) < 1e-6f);
  check(legacy.getParameters().width == 1);
  // Actual AudioStream adapter vs plain engine: same PCM input, automation and conversion.
  Embedded embedded;
  HorizonEngine embeddedEngine(44100.,128,HorizonEngine::Compatibility::Embedded);
  for (int block=0; block<100; ++block) {
    params.width = block < 30 ? 0 : .9f;
    params.dynWidth = .7f; params.mix = block < 60 ? .8f : 0;
    params.dirt = block < 50 ? .2f : .9f;
    embedded.setParameters(params); embeddedEngine.setParameters(params);
    auto* l = AudioStream::allocate(); auto* r = AudioStream::allocate();
    float a[128], b[128];
    for (int i=0; i<128; ++i) {
      l->data[i] = i == 0 ? -32768 : static_cast<int16_t>((block*127+i*379)%65536-32768);
      r->data[i] = static_cast<int16_t>(32767-i*211);
      a[i] = l->data[i]/32768.0f; b[i] = r->data[i]/32768.0f;
    }
    embedded.feed(l,r);
    embeddedEngine.processBlock(a,b,a,b,128,44100.);
    for (int i=0; i<128; ++i) {
      check(pcm[0][i] == static_cast<int16_t>(a[i]*32767.0f));
      check(pcm[1][i] == static_cast<int16_t>(b[i]*32767.0f));
    }
    check(embedded.getTelemetry().width == embeddedEngine.getTelemetry().width);
    check(embedded.getTelemetry().transient == embeddedEngine.getTelemetry().transient);
  }
  std::puts("engine contracts, host correspondence, 100 embedded PCM/automation blocks: passed");
}
