#pragma once
#include "Arduino.h"
#include <Audio.h>
#include <AudioStream.h>
#include "HorizonEngine.h"

// Studio note: wrapper that keeps the whole chain coherent—exposes a handful of
// musical controls, smooths them, then marches audio through the blocks in a way
// that stays Teensy-safe and scope-friendly.

class AudioHorizon : public AudioStream {
public:
  AudioHorizon();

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

  // Telemetry for scope/debug builds
  float getBlockWidth() const;
  float getBlockTransient() const;
  float getLimiterGain() const;
  float getLimiterGRdB() const;
  LimiterLookahead::Telemetry getLimiterTelemetry() const;
  bool getLimiterClipFlagAndClear();

  void setParameters(const HorizonParameters& parameters);
  const HorizonParameters& getParameters() const;
  HorizonTelemetry getTelemetry() const;
  int getLatencySamples() const;

  virtual void update() override;

private:
  audio_block_t* inputQueueArray[2]{nullptr, nullptr};

  HorizonEngine _engine;
};
