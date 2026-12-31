#include "PluginProcessor.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>

static void check(bool ok, const char* why) {
  if (!ok) { std::fprintf(stderr, "%s\n", why); std::exit(1); }
}
int main() {
  juce::ScopedJuceInitialiser_GUI juce;
  HorizonAudioProcessor plugin;
  const char* ids[] = {"width","dynWidth","transient","midTilt","airFreq","airGain","lowAnchor","dirt",
    "limitCeiling","limitRelease","limitLook","limitTilt","limitMix","limitLink","mix","outTrim"};
  const float defaults[] = {.6f,.35f,.5f,0,10000,2,100,.1f,-1,80,5.8f,0,.7f,0,.6f,0};
  const float minimums[] = {0,0,0,-6,4000,-6,40,0,-12,20,1,-3,0,0,0,-12};
  const float maximums[] = {1,1,1,6,16000,6,250,1,-.1f,200,8,3,1,1,1,6};
  auto& state = plugin.getValueTreeState();
  check(plugin.getParameters().size() == 16, "parameter count changed");
  for (int i=0; i<16; ++i) {
    auto* p = state.getParameter(ids[i]); check(p != nullptr, "missing parameter ID");
    check(plugin.getParameters()[i] == p, "parameter order changed");
    check(std::fabs(state.getRawParameterValue(ids[i])->load()-defaults[i]) < (i == 4 ? .002f : 2e-6f), "default changed");
    const auto& range = p->getNormalisableRange();
    check(range.start == minimums[i] && range.end == maximums[i], "parameter range changed");
    check(range.interval == (i == 4 ? .001f : i == 6 ? .01f : i == 13 ? 1.f : 0.f), "parameter interval changed");
    check(range.skew == (i == 4 ? .35f : i == 6 ? .4f : 1.f), "parameter skew changed");
  }
  check(state.getParameter("limitLink")->getAllValueStrings() == juce::StringArray{"Linked", "Mid/Side"}, "link choices changed");
  // Exercise persistence for every target, not just the three used by the DSP comparison.
  HorizonAudioProcessor session, loaded;
  for (int i=0; i<16; ++i)
    session.getValueTreeState().getParameter(ids[i])->setValueNotifyingHost((i+1)/17.f);
  juce::MemoryBlock sessionBytes;
  session.getStateInformation(sessionBytes);
  auto xml = juce::AudioProcessor::getXmlFromBinary(sessionBytes.getData(), static_cast<int>(sessionBytes.getSize()));
  check(xml && xml->hasTagName("HORIZON_STATE") && xml->getNumChildElements() == 16, "session XML schema changed");
  for (auto* child : xml->getChildIterator())
    check(child->hasTagName("PARAM") && child->hasAttribute("id") && child->hasAttribute("value"), "session parameter schema changed");
  loaded.setStateInformation(sessionBytes.getData(), static_cast<int>(sessionBytes.getSize()));
  for (auto id : ids)
    check(session.getValueTreeState().getRawParameterValue(id)->load() == loaded.getValueTreeState().getRawParameterValue(id)->load(), "nondefault session target changed");
  state.getParameter("width")->setValueNotifyingHost(.1f);
  state.getParameter("limitLink")->setValueNotifyingHost(1);
  state.getParameter("mix")->setValueNotifyingHost(.8f);
  juce::MemoryBlock saved;
  plugin.getStateInformation(saved);
  HorizonAudioProcessor restored;
  restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
  for (auto id : ids) check(state.getRawParameterValue(id)->load() == restored.getValueTreeState().getRawParameterValue(id)->load(), "state round trip changed a target");
  HostHorizonProcessor reference;
  for (double rate : {44100., 48000., 96000., 192000., 384000.})
  for (int frames : {1, 127, 128, 512, 1024}) {
    plugin.setRateAndBufferSizeDetails(rate,frames);
    restored.setRateAndBufferSizeDetails(rate,frames);
    plugin.prepareToPlay(rate,frames);
    restored.prepareToPlay(rate,frames);
    reference.prepareToPlay(rate,frames);
    reference.setWidth(.1f); reference.setLimiterLinkMode(LimiterLookahead::LinkMode::MidSide); reference.setMix(.8f);
    check(plugin.getLatencySamples() == reference.getLatencySamples(), "reported latency mismatch");
    juce::MidiBuffer midi;
    bool heardOutput = false;
    for (int block=0; block<30 || block*frames<plugin.getLatencySamples()+4096; ++block) {
      juce::AudioBuffer<float> a(2,frames), b(2,frames);
      float left[1024], right[1024];
      for (int i=0; i<frames; ++i) {
        left[i] = (i%31-15)*.03f; right[i] = -left[i];
        a.setSample(0,i,left[i]); a.setSample(1,i,right[i]);
        b.setSample(0,i,left[i]); b.setSample(1,i,right[i]);
      }
      plugin.processBlock(a,midi); restored.processBlock(b,midi);
      reference.processBlock(left,right,left,right,frames,rate);
      for (int i=0; i<frames; ++i) {
        heardOutput = heardOutput || std::fabs(a.getSample(0,i)) > 1e-6f;
        check(a.getSample(0,i)==b.getSample(0,i) && a.getSample(1,i)==b.getSample(1,i), "restored sound differs");
        check(std::fabs(a.getSample(0,i)-left[i])<2e-6f && std::fabs(a.getSample(1,i)-right[i])<2e-6f, "plugin/engine correspondence failed");
      }
    }
    check(heardOutput, "format comparison never passed the startup delay");
  }
  juce::MidiBuffer midi;
  for (int channels : {0, 1, 3}) {
    juce::AudioBuffer<float> unsupported(channels,128);
    for (int ch=0; ch<channels; ++ch)
      for (int i=0; i<128; ++i) unsupported.setSample(ch,i,.5f);
    plugin.processBlock(unsupported,midi);
    check(unsupported.getNumChannels()==channels, "callback resized unsupported buffer");
    for (int ch=0; ch<channels; ++ch)
      check(unsupported.getMagnitude(ch,0,128)==0, "unsupported layout was not safely silenced");
  }
  std::puts("plugin IDs/defaults/order, state round trip, engine correspondence, latency, layout guard: passed");
}
