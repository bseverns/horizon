#pragma once

#include <algorithm>
#include <cmath>

#include "HorizonParameters.h"
#include "HorizonTelemetry.h"
#include "AirEQ.h"
#include "DynWidth.h"
#include "LimiterLookahead.h"
#include "MSMatrix.h"
#include "ParamSmoother.h"
#include "SoftSaturation.h"
#include "TiltEQ.h"
#include "TransientDetector.h"

class HorizonEngine {
public:
  enum class Compatibility { Host, Embedded };
  HorizonEngine(double sampleRate = 44100.0, int blockSize = 128,
                Compatibility compatibility = Compatibility::Host);

  void setParameters(const HorizonParameters& parameters);
  const HorizonParameters& getParameters() const { return _parameters; }
  HorizonTelemetry getTelemetry() const;

  void prepareToPlay(double sampleRate, int blockSize);

  void setWidth(float w);
  void setDynWidth(float a);
  void setTransientSens(float s);
  void setMidTilt(float dBPerOct);
  void setSideAir(float freqHz, float gainDb);
  void setLowAnchor(float hz);
  void setDirt(float amt);
  void setCeiling(float dB);
  void setLimiterReleaseMs(float ms);
  void setLimiterLookaheadMs(float ms);
  void setLimiterDetectorTilt(float dBPerOct);
  void setLimiterLinkMode(LimiterLookahead::LinkMode mode);
  void setLimiterMix(float m);
  void setLimiterBypass(bool on);
  void setMix(float m);
  void setOutputTrim(float dB);

  void processBlock(float* inL,
                    float* inR,
                    float* outL,
                    float* outR,
                    int numFrames,
                    double sampleRate);

  float getBlockWidth() const;
  float getBlockTransient() const;
  float getLimiterGain() const;
  float getLimiterGRdB() const;
  int getLatencySamples() const { return _limiter.getLatencySamples(); }
  LimiterLookahead::Telemetry getLimiterTelemetry() const;
  bool getLimiterClipFlagAndClear();

private:
  float clampf(float x, float lo, float hi) const;
  void updateForSampleRate(double sampleRate, int blockSize, bool resetState);
  void refreshSmoothers();
  void resetSmoothersToTargets();

  HorizonParameters _parameters;
  Compatibility _compatibility;
  bool _hasProcessed;

  // Smoothers
  ParamSmoother _widthSm;
  ParamSmoother _dynWidthSm;
  ParamSmoother _transientSm;
  ParamSmoother _midTiltSm;
  ParamSmoother _sideAirFreqSm;
  ParamSmoother _sideAirGainSm;
  ParamSmoother _lowAnchorSm;
  ParamSmoother _dirtSm;
  ParamSmoother _ceilingSm;
  ParamSmoother _limiterReleaseSm;
  ParamSmoother _limiterLookaheadSm;
  ParamSmoother _limiterTiltSm;
  ParamSmoother _limiterMixSm;
  ParamSmoother _mixSm;
  ParamSmoother _outTrimSm;

  // DSP blocks
  MSMatrix _ms;
  TiltEQ _midTilt;
  AirEQ _sideAir;
  DynWidth _dynWidth;
  TransientDetector _detector;
  SoftSaturation _softSat;
  LimiterLookahead _limiter;
  static constexpr int kDryBufferSize = 4096;
  float _dryBufferL[kDryBufferSize]{};
  float _dryBufferR[kDryBufferSize]{};
  int _dryWriteIdx = 0;

  // Cached telemetry
  float _telemetryWidth;
  float _telemetryTransient;
  float _telemetryLimiterGain;
  LimiterLookahead::Telemetry _limiterTelemetry;

  double _sampleRate;
  int _blockSize;
};