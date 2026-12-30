// Teensy adapter: fixed-pool AudioStream blocks and PCM16 conversion only.
// The shared engine retains the historical embedded smoothing/startup contract.
#include "Horizon.h"

static inline audio_block_t** clear_input_queue(audio_block_t* (&queue)[2]) {
  queue[0] = nullptr;
  queue[1] = nullptr;
  return queue;
}

AudioHorizon::AudioHorizon()
  : AudioStream(2, clear_input_queue(inputQueueArray)),
    _engine(AUDIO_SAMPLE_RATE_EXACT, AUDIO_BLOCK_SAMPLES,
            HorizonEngine::Compatibility::Embedded) {}

void AudioHorizon::setWidth(float w) { _engine.setWidth(w); }
void AudioHorizon::setDynWidth(float a) { _engine.setDynWidth(a); }
void AudioHorizon::setTransientSens(float s) { _engine.setTransientSens(s); }
void AudioHorizon::setMidTilt(float dBPerOct) { _engine.setMidTilt(dBPerOct); }
void AudioHorizon::setSideAir(float freqHz, float gainDb) { _engine.setSideAir(freqHz, gainDb); }
void AudioHorizon::setLowAnchor(float hz) { _engine.setLowAnchor(hz); }
void AudioHorizon::setDirt(float amt) { _engine.setDirt(amt); }
void AudioHorizon::setCeiling(float dB) { _engine.setCeiling(dB); }
void AudioHorizon::setLimiterReleaseMs(float ms) { _engine.setLimiterReleaseMs(ms); }
void AudioHorizon::setLimiterLookaheadMs(float ms) { _engine.setLimiterLookaheadMs(ms); }
void AudioHorizon::setLimiterDetectorTilt(float dBPerOct) { _engine.setLimiterDetectorTilt(dBPerOct); }
void AudioHorizon::setLimiterLinkMode(LimiterLookahead::LinkMode mode) { _engine.setLimiterLinkMode(mode); }
void AudioHorizon::setLimiterMix(float m) { _engine.setLimiterMix(m); }
void AudioHorizon::setLimiterBypass(bool on) { _engine.setLimiterBypass(on); }
void AudioHorizon::setMix(float m) { _engine.setMix(m); }
void AudioHorizon::setOutputTrim(float dB) { _engine.setOutputTrim(dB); }
float AudioHorizon::getBlockWidth() const { return _engine.getBlockWidth(); }
float AudioHorizon::getBlockTransient() const { return _engine.getBlockTransient(); }
float AudioHorizon::getLimiterGain() const { return _engine.getLimiterGain(); }
float AudioHorizon::getLimiterGRdB() const { return _engine.getLimiterGRdB(); }
LimiterLookahead::Telemetry AudioHorizon::getLimiterTelemetry() const { return _engine.getLimiterTelemetry(); }
bool AudioHorizon::getLimiterClipFlagAndClear() { return _engine.getLimiterClipFlagAndClear(); }

void AudioHorizon::setParameters(const HorizonParameters& p) { _engine.setParameters(p); }
const HorizonParameters& AudioHorizon::getParameters() const { return _engine.getParameters(); }
HorizonTelemetry AudioHorizon::getTelemetry() const { return _engine.getTelemetry(); }
int AudioHorizon::getLatencySamples() const { return _engine.getLatencySamples(); }

void AudioHorizon::update() {
  audio_block_t* inL = receiveReadOnly(0);
  audio_block_t* inR = receiveReadOnly(1);
  if (!inL || !inR) {
    if (inL) release(inL);
    if (inR) release(inR);
    return;
  }
  // PJRC allocate uses its existing fixed AudioMemory pool, not the heap.
  audio_block_t* outL = allocate();
  audio_block_t* outR = allocate();
  if (!outL || !outR) {
    if (outL) release(outL);
    if (outR) release(outR);
    release(inL); release(inR);
    return;
  }
  float left[AUDIO_BLOCK_SAMPLES], right[AUDIO_BLOCK_SAMPLES];
  for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
    left[i] = inL->data[i] * (1.0f / 32768.0f);
    right[i] = inR->data[i] * (1.0f / 32768.0f);
  }
  _engine.processBlock(left, right, left, right, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT);
  // Preserve asymmetric /32768 input and *32767 truncated output conversion.
  // Engine output is already clamped to [-1,1], hence ±32767 here.
  for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
    outL->data[i] = static_cast<int16_t>(left[i] * 32767.0f);
    outR->data[i] = static_cast<int16_t>(right[i] * 32767.0f);
  }
  transmit(outL, 0); transmit(outR, 1);
  release(inL); release(inR); release(outL); release(outR);
}
