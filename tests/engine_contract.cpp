#include "HorizonEngine.h"
#include "HorizonParameters.h"
#include "HorizonTelemetry.h"
#include "host/HostHorizonProcessor.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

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
  std::puts("engine parameters, telemetry, host adapter and legacy smoothing: passed");
}
