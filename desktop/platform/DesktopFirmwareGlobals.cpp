#include "mtStructs.h"
#include "platform_math.h"
#include "sampleRecorder/sampleRecorder.h"
#include "core/songTimer.h"

#include <cmath>
#include <cstdint>

strMtProject mtProject{};
strMtConfig mtConfig{};
cSampleRecorder sampleRecorder;
cSongTimer songTimer;
elapsedMillisAudio songTimeCounter;

void disableAudioInterrupt() {}
void enableAudioInterrupt() {}

int16_t sin_q15(int16_t value)
{
    constexpr double kTwoPi = 6.28318530717958647692;
    const double angle = static_cast<double>(value) * (kTwoPi / 32768.0);
    const double sample = std::sin(angle) * 32767.0;
    return static_cast<int16_t>(sample);
}

// Audio export is handled by the DAW host in the desktop plugin.
void cbkSetCurrentExporterOnLastStep() {}

uint8_t isEditMode() { return 0; }
uint8_t isMultiSelection() { return 0; }
int16_t getActualTrack() { return mtProject.values.actualTrack; }

void cSampleRecorder::update() {}
void cSampleRecorder::start(uint32_t) {}
void cSampleRecorder::stop() {}
void cSampleRecorder::initDisplayControls() {}

void cSongTimer::start() {}
void cSongTimer::stop() {}

void cbkTurnOffPerformanceMode() {}
