#pragma once

#include <cstdint>

class cSampleRecorder
{
  public:
    enum sourceType
    {
        sourceTypeLineIn,
        sourceTypeRadio,
        sourceTypeMicLG,
        sourceTypeMicHG,
        sourceTypeUsb,
    };

    struct RecorderConfig
    {
        uint8_t source = sourceTypeLineIn;
    } recorderConfig;

    uint8_t recordInProgressFlag = 0;
    bool waitForPreRollEnd = false;
};

extern cSampleRecorder sampleRecorder;
