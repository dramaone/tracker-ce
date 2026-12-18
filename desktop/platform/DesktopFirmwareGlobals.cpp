#include "mtStructs.h"
#include "platform_math.h"

#include <cmath>
#include <cstdint>

strMtProject mtProject{};
strMtConfig mtConfig{};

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

bool isEditMode() { return false; }
bool isMultiSelection() { return false; }
