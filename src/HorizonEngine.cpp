// HorizonEngine lifts the AudioHorizon signal path into a plain C++
// wrapper for DAWs, tests, or any non-Teensy host. Same DSP toys, but fed by
// raw float buffers instead of PJRC audio blocks.
#include "HorizonEngine.h"

namespace {
constexpr float kLimiterCeilingMinDb = -12.0f;
constexpr float kLimiterCeilingMaxDb = -0.1f;
constexpr float kOutputClamp = 1.0f;
constexpr float kParamSmoothMs = 35.0f;
constexpr float kMixSmoothMs = 28.0f;
constexpr double kDefaultSampleRate = 44100.0;
constexpr double kMaxSampleRate = 384000.0;
constexpr int kDefaultBlockSize = 128;

double boundedSampleRate(double sampleRate, double fallback) {
  if (!std::isfinite(sampleRate) || sampleRate <= 0.0) {
    return fallback;
  }
  return sampleRate > kMaxSampleRate ? kMaxSampleRate : sampleRate;
}
}

HorizonEngine::HorizonEngine(double sampleRate, int blockSize, Compatibility compatibility)
  : _compatibility(compatibility),
    _hasProcessed(false),
    _limiter(compatibility == Compatibility::Embedded ? static_cast<float>(sampleRate) : 44100.0f,
             compatibility == Compatibility::Embedded ? blockSize : 128),
    _telemetryWidth(_parameters.width),
    _telemetryTransient(0.0f),
    _telemetryLimiterGain(1.0f),
    _limiterTelemetry{0.0f, 0.0f, 0.0f},
    _sampleRate(boundedSampleRate(sampleRate, kDefaultSampleRate)),
    _blockSize(blockSize > 0 ? blockSize : kDefaultBlockSize) {
  refreshSmoothers();
  if (_compatibility == Compatibility::Host) resetSmoothersToTargets();

  if (_compatibility == Compatibility::Host) _dynWidth.setSampleRate(static_cast<float>(_sampleRate));
  _dynWidth.setBaseWidth(_parameters.width);
  _dynWidth.setDynAmount(_parameters.dynWidth);
  _dynWidth.setLowAnchorHz(_parameters.lowAnchorHz);
  if (_compatibility == Compatibility::Host) _detector.setSampleRate(static_cast<float>(_sampleRate));
  _detector.setSensitivity(_parameters.transientSens);
  if (_compatibility == Compatibility::Host) _midTilt.setSampleRate(static_cast<float>(_sampleRate));
  _midTilt.setTiltDbPerOct(_parameters.midTiltDbPerOct);
  if (_compatibility == Compatibility::Host) _sideAir.setSampleRate(static_cast<float>(_sampleRate));
  _sideAir.setFreqAndGain(_parameters.sideAirFreqHz, _parameters.sideAirGainDb);
  _softSat.setAmount(_parameters.dirt);
  if (_compatibility == Compatibility::Host) _limiter.setSampleRate(static_cast<float>(_sampleRate));
  _limiter.setup();
  _limiter.setCeilingDb(_parameters.ceilingDb);
  _limiter.setReleaseMs(_parameters.limiterReleaseMs);
  _limiter.setLookaheadMs(_parameters.limiterLookaheadMs);
  _limiter.setDetectorTiltDbPerOct(_parameters.limiterTiltDbPerOct);
  _limiter.setLinkMode(_parameters.limiterLink);
  _limiter.setMix(_parameters.limiterMix);
}

void HorizonEngine::prepareToPlay(double sampleRate, int blockSize) {
  updateForSampleRate(sampleRate, blockSize, true);
  _hasProcessed = false;
}

float HorizonEngine::clampf(float x, float lo, float hi) const {
  // Avoid std::min/max here to dodge Arduino-style macros that shadow them in
  // some host builds. Keep the clamp branchy-but-straightforward.
  if (!std::isfinite(x)) {
    return lo;
  }
  if (x < lo) {
    return lo;
  }
  if (x > hi) {
    return hi;
  }
  return x;
}

void HorizonEngine::updateForSampleRate(double sampleRate,
                                               int blockSize,
                                               bool resetState) {
  if (_compatibility == Compatibility::Embedded) return;
  double desiredRate = boundedSampleRate(sampleRate, _sampleRate);
  int desiredBlockSize = (blockSize > 0) ? blockSize : _blockSize;

  bool rateChanged = std::fabs(desiredRate - _sampleRate) > 1e-6;
  bool blockChanged = desiredBlockSize != _blockSize;
  if (!rateChanged && !blockChanged && !resetState) {
    return;
  }

  _sampleRate = desiredRate;
  _blockSize = desiredBlockSize;

  refreshSmoothers();
  if (resetState) {
    resetSmoothersToTargets();
  }

  _dynWidth.setSampleRate(static_cast<float>(_sampleRate));
  _dynWidth.setLowAnchorHz(_parameters.lowAnchorHz);
  if (resetState) {
    _dynWidth.reset();
  }

  _detector.setSampleRate(static_cast<float>(_sampleRate));
  if (resetState) {
    _detector.reset();
  }

  _midTilt.setSampleRate(static_cast<float>(_sampleRate));
  _sideAir.setSampleRate(static_cast<float>(_sampleRate));
  if (resetState) {
    _midTilt.reset();
    _sideAir.reset();
  }

  _limiter.setSampleRate(static_cast<float>(_sampleRate));
  _limiter.setReleaseMs(_parameters.limiterReleaseMs);
  _limiter.setLookaheadMs(_parameters.limiterLookaheadMs);
  if (resetState) {
    _limiter.reset();
    std::fill_n(_dryBufferL, kDryBufferSize, 0.0f);
    std::fill_n(_dryBufferR, kDryBufferSize, 0.0f);
    _dryWriteIdx = 0;
  }
}

void HorizonEngine::refreshSmoothers() {
  // ponytail: two historical smoothing contracts, not two DSP chains.
  if (_compatibility == Compatibility::Embedded) {
    _widthSm.setSmoothing(.08f);
    _dynWidthSm.setSmoothing(.08f);
    _transientSm.setSmoothing(.08f);
    _midTiltSm.setSmoothing(.08f);
    _sideAirFreqSm.setSmoothing(.08f);
    _sideAirGainSm.setSmoothing(.08f);
    _lowAnchorSm.setSmoothing(.08f);
    _dirtSm.setSmoothing(.08f);
    _ceilingSm.setSmoothing(.08f);
    _limiterReleaseSm.setSmoothing(.08f);
    _limiterLookaheadSm.setSmoothing(.08f);
    _limiterTiltSm.setSmoothing(.08f);
    _limiterMixSm.setSmoothing(.08f);
    _mixSm.setSmoothing(.1f);
    _outTrimSm.setSmoothing(.1f);
    return;
  }
  _widthSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _dynWidthSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _transientSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _midTiltSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _sideAirFreqSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _sideAirGainSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _lowAnchorSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _dirtSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _ceilingSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _limiterReleaseSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _limiterLookaheadSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _limiterTiltSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _limiterMixSm.setTimeConstantMs(kParamSmoothMs, _sampleRate, _blockSize);
  _mixSm.setTimeConstantMs(kMixSmoothMs, _sampleRate, _blockSize);
  _outTrimSm.setTimeConstantMs(kMixSmoothMs, _sampleRate, _blockSize);
}

void HorizonEngine::resetSmoothersToTargets() {
  _widthSm.reset(_parameters.width);
  _dynWidthSm.reset(_parameters.dynWidth);
  _transientSm.reset(_parameters.transientSens);
  _midTiltSm.reset(_parameters.midTiltDbPerOct);
  _sideAirFreqSm.reset(_parameters.sideAirFreqHz);
  _sideAirGainSm.reset(_parameters.sideAirGainDb);
  _lowAnchorSm.reset(_parameters.lowAnchorHz);
  _dirtSm.reset(_parameters.dirt);
  _ceilingSm.reset(_parameters.ceilingDb);
  _limiterReleaseSm.reset(_parameters.limiterReleaseMs);
  _limiterLookaheadSm.reset(_parameters.limiterLookaheadMs);
  _limiterTiltSm.reset(_parameters.limiterTiltDbPerOct);
  _limiterMixSm.reset(_parameters.limiterMix);
  _mixSm.reset(_parameters.mix);
  _outTrimSm.reset(_parameters.outputTrimDb);
}

void HorizonEngine::setWidth(float w) {
  _parameters.width = clampf(w, 0.0f, 1.0f);
}

void HorizonEngine::setDynWidth(float a) {
  _parameters.dynWidth = clampf(a, 0.0f, 1.0f);
}

void HorizonEngine::setTransientSens(float s) {
  _parameters.transientSens = clampf(s, 0.0f, 1.0f);
}

void HorizonEngine::setMidTilt(float dBPerOct) {
  _parameters.midTiltDbPerOct = clampf(dBPerOct, -6.0f, 6.0f);
}

void HorizonEngine::setSideAir(float freqHz, float gainDb) {
  _parameters.sideAirFreqHz = clampf(freqHz, 4000.0f, 16000.0f);
  _parameters.sideAirGainDb = clampf(gainDb, -6.0f, 6.0f);
}

void HorizonEngine::setLowAnchor(float hz) {
  _parameters.lowAnchorHz = clampf(hz, 40.0f, 250.0f);
}

void HorizonEngine::setDirt(float amt) {
  _parameters.dirt = clampf(amt, 0.0f, 1.0f);
}

void HorizonEngine::setCeiling(float dB) {
  _parameters.ceilingDb = clampf(dB, kLimiterCeilingMinDb, kLimiterCeilingMaxDb);
}

void HorizonEngine::setLimiterReleaseMs(float ms) {
  _parameters.limiterReleaseMs = clampf(ms, 20.0f, 200.0f);
}

void HorizonEngine::setLimiterLookaheadMs(float ms) {
  _parameters.limiterLookaheadMs = clampf(ms, 1.0f, 8.0f);
}

void HorizonEngine::setLimiterDetectorTilt(float dBPerOct) {
  _parameters.limiterTiltDbPerOct = clampf(dBPerOct, -3.0f, 3.0f);
}

void HorizonEngine::setLimiterLinkMode(LimiterLookahead::LinkMode mode) {
  _parameters.limiterLink = mode;
}

void HorizonEngine::setLimiterMix(float m) {
  _parameters.limiterMix = clampf(m, 0.0f, 1.0f);
}

void HorizonEngine::setLimiterBypass(bool on) {
  _parameters.limiterBypass = on;
}

void HorizonEngine::setMix(float m) {
  _parameters.mix = clampf(m, 0.0f, 1.0f);
  if (!_hasProcessed) {
    _mixSm.reset(_parameters.mix);
  }
}

void HorizonEngine::setOutputTrim(float dB) {
  _parameters.outputTrimDb = clampf(dB, -12.0f, 6.0f);
}

void HorizonEngine::processBlock(float* inL,
                                        float* inR,
                                        float* outL,
                                        float* outR,
                                        int numFrames,
                                        double sampleRate) {
  updateForSampleRate(sampleRate, numFrames, false);

  if (!inL || !inR || !outL || !outR || numFrames <= 0) {
    return;
  }

  float width      = _widthSm.process(_parameters.width);
  float dynAmt     = _dynWidthSm.process(_parameters.dynWidth);
  float sens       = _transientSm.process(_parameters.transientSens);
  float midTiltDb  = _midTiltSm.process(_parameters.midTiltDbPerOct);
  float airFreq    = _sideAirFreqSm.process(_parameters.sideAirFreqHz);
  float airGainDb  = _sideAirGainSm.process(_parameters.sideAirGainDb);
  float lowAnchor  = _lowAnchorSm.process(_parameters.lowAnchorHz);
  float dirtAmt    = _dirtSm.process(_parameters.dirt);
  float ceilingDb  = _ceilingSm.process(_parameters.ceilingDb);
  float limRelease = _limiterReleaseSm.process(_parameters.limiterReleaseMs);
  float limLook    = _limiterLookaheadSm.process(_parameters.limiterLookaheadMs);
  float limTilt    = _limiterTiltSm.process(_parameters.limiterTiltDbPerOct);
  float limMix     = _limiterMixSm.process(_parameters.limiterMix);
  float mix        = _mixSm.process(_parameters.mix);
  float outTrimDb  = _outTrimSm.process(_parameters.outputTrimDb);
  float outTrimLin = std::pow(10.0f, 0.05f * outTrimDb);

  _dynWidth.setBaseWidth(width);
  _dynWidth.setDynAmount(dynAmt);
  _dynWidth.setLowAnchorHz(lowAnchor);
  _detector.setSensitivity(sens);
  _midTilt.setTiltDbPerOct(midTiltDb);
  _sideAir.setFreqAndGain(airFreq, airGainDb);
  _softSat.setAmount(dirtAmt);
  _limiter.setCeilingDb(ceilingDb);
  _limiter.setReleaseMs(limRelease);
  _limiter.setLookaheadMs(limLook);
  _limiter.setDetectorTiltDbPerOct(limTilt);
  _limiter.setLinkMode(_parameters.limiterLink);
  _limiter.setMix(limMix);
  _limiter.setBypass(_parameters.limiterBypass);

  for (int i = 0; i < numFrames; ++i) {
    float l = inL[i];
    float r = inR[i];
    if (!std::isfinite(l)) l = 0.0f;
    if (!std::isfinite(r)) r = 0.0f;

    _dryBufferL[_dryWriteIdx] = l;
    _dryBufferR[_dryWriteIdx] = r;
    int dryReadIdx = _dryWriteIdx - _limiter.getLatencySamples();
    if (dryReadIdx < 0) dryReadIdx += kDryBufferSize;
    const float dryL = _dryBufferL[dryReadIdx];
    const float dryR = _dryBufferR[dryReadIdx];
    _dryWriteIdx = (_dryWriteIdx + 1) % kDryBufferSize;

    float m, s;
    _ms.encode(l, r, m, s);

    m = _midTilt.processSample(m);
    s = _sideAir.processSample(s);

    float detectorIn = 0.5f * (std::fabs(m) + std::fabs(s));
    float activity = _detector.processSample(detectorIn);
    _telemetryTransient = activity;

    _dynWidth.processSample(m, s, activity);
    _telemetryWidth = _dynWidth.getLastWidth();

    float wetL, wetR;
    _ms.decode(m, s, wetL, wetR);

    _limiter.processStereo(wetL, wetR);
    _telemetryLimiterGain = _limiter.getGain();

    _softSat.processStereo(wetL, wetR);

    wetL *= outTrimLin;
    wetR *= outTrimLin;

    outL[i] = clampf(dryL + mix * (wetL - dryL), -kOutputClamp, kOutputClamp);
    outR[i] = clampf(dryR + mix * (wetR - dryR), -kOutputClamp, kOutputClamp);
  }

  _limiterTelemetry = _limiter.getTelemetry();
  _hasProcessed = true;
}

float HorizonEngine::getBlockWidth() const {
  return _telemetryWidth;
}

float HorizonEngine::getBlockTransient() const {
  return _telemetryTransient;
}

float HorizonEngine::getLimiterGain() const {
  return _telemetryLimiterGain;
}

float HorizonEngine::getLimiterGRdB() const {
  return _limiter.getGRdB();
}

LimiterLookahead::Telemetry HorizonEngine::getLimiterTelemetry() const {
  return _limiterTelemetry;
}

bool HorizonEngine::getLimiterClipFlagAndClear() {
  return _limiter.getClipFlagAndClear();
}
void HorizonEngine::setParameters(const HorizonParameters& p) {
  setWidth(p.width); setDynWidth(p.dynWidth); setTransientSens(p.transientSens);
  setMidTilt(p.midTiltDbPerOct); setSideAir(p.sideAirFreqHz, p.sideAirGainDb);
  setLowAnchor(p.lowAnchorHz); setDirt(p.dirt); setCeiling(p.ceilingDb);
  setLimiterReleaseMs(p.limiterReleaseMs); setLimiterLookaheadMs(p.limiterLookaheadMs);
  setLimiterDetectorTilt(p.limiterTiltDbPerOct); setLimiterMix(p.limiterMix);
  setLimiterLinkMode(p.limiterLink); setLimiterBypass(p.limiterBypass);
  setMix(p.mix); setOutputTrim(p.outputTrimDb);
}

HorizonTelemetry HorizonEngine::getTelemetry() const {
  return {_telemetryWidth, _telemetryTransient, _telemetryLimiterGain,
          getLimiterGRdB(), _limiterTelemetry, getLatencySamples()};
}
