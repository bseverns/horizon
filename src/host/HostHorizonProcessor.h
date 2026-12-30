#pragma once
#include "HorizonEngine.h"

// Source-compatible host adapter. All float DSP lives in HorizonEngine.
class HostHorizonProcessor : public HorizonEngine {
public:
  HostHorizonProcessor(double sampleRate = 44100.0, int blockSize = 128)
    : HorizonEngine(sampleRate, blockSize) {}
};
