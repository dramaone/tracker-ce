#include "mtStructs.h"
#include "platform_math.h"
#include "DesktopSampleRecorderStub.h"
#include "core/songTimer.h"
#include "DesktopInterfaceStubs.h"

#include <cmath>
#include <cstdint>

// The desktop build omits the hardware-backed interface popup implementation.
// Keep the firmware's function-key validation count available to shared config code.
extern const uint8_t kMenuModulesCount = 11;

strMtProject mtProject{};
strMtConfig mtConfig{};
DesktopPatternEditorState patternEditor;
DesktopInterfaceGlobals interfaceGlobals;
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
int16_t getActualTrack() { return 0; }

void cSongTimer::start() {}
void cSongTimer::stop() {}

void cbkTurnOffPerformanceMode() {}

namespace
{
constexpr uint8_t kDesktopFxIds[FX_COUNT] = {
    Sequencer::strFxConsts::enFxType::FX_TYPE_NONE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_OFF,
    Sequencer::strFxConsts::enFxType::FX_TYPE_VOLUME,
    Sequencer::strFxConsts::enFxType::FX_TYPE_PANNING,
    Sequencer::strFxConsts::enFxType::FX_TYPE_MICROTUNING,
    Sequencer::strFxConsts::enFxType::FX_TYPE_GLIDE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_TEMPO,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SWING,
    Sequencer::strFxConsts::enFxType::FX_TYPE_MICROMOVE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_GATE_LENGTH,
    Sequencer::strFxConsts::enFxType::FX_TYPE_CHANCE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_ROLL,
    Sequencer::strFxConsts::enFxType::FX_TYPE_ARP,
    Sequencer::strFxConsts::enFxType::FX_TYPE_RANDOM_NOTE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_RANDOM_INSTRUMENT,
    Sequencer::strFxConsts::enFxType::FX_TYPE_RANDOM_VALUE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_RANDOM_VOLUME,
    Sequencer::strFxConsts::enFxType::FX_TYPE_REVERSE_PLAYBACK,
    Sequencer::strFxConsts::enFxType::FX_TYPE_POSITION,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SAMPLE_SLICE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_VOLUME_LFO,
    Sequencer::strFxConsts::enFxType::FX_TYPE_PANNING_LFO,
    Sequencer::strFxConsts::enFxType::FX_TYPE_FILTER_LFO,
    Sequencer::strFxConsts::enFxType::FX_TYPE_POSITION_LFO,
    Sequencer::strFxConsts::enFxType::FX_TYPE_FINETUNE_LFO,
    Sequencer::strFxConsts::enFxType::FX_TYPE_OVERDRIVE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_FILTER_LOWPASS,
    Sequencer::strFxConsts::enFxType::FX_TYPE_FILTER_BANDPASS,
    Sequencer::strFxConsts::enFxType::FX_TYPE_FILTER_HIGHPASS,
    Sequencer::strFxConsts::enFxType::FX_TYPE_DELAY_SEND,
    Sequencer::strFxConsts::enFxType::FX_TYPE_REVERB_SEND,
    Sequencer::strFxConsts::enFxType::FX_TYPE_BIT_DEPTH,
    Sequencer::strFxConsts::enFxType::FX_TYPE_TUNE,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SLIDE_UP,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SLIDE_DOWN,
    Sequencer::strFxConsts::enFxType::FX_TYPE_AMP_ENV,
    Sequencer::strFxConsts::enFxType::FX_TYPE_FILTER_ENV,
    Sequencer::strFxConsts::enFxType::FX_TYPE_GRANULAR_LENGTH,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SEND_CC_A,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SEND_CC_B,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SEND_CC_C,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SEND_CC_D,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SEND_CC_E,
    Sequencer::strFxConsts::enFxType::FX_TYPE_SEND_CC_F,
    Sequencer::strFxConsts::enFxType::FX_TYPE_MIDI_CHORD,
    Sequencer::strFxConsts::enFxType::FX_TYPE_BREAK_PATTERN,
};
}

uint8_t DesktopInterfaceGlobals::fxIdToName(uint8_t id) const
{
    for (uint8_t index = 0; index < FX_COUNT; ++index)
    {
        if (kDesktopFxIds[index] == id)
            return index;
    }
    return 0;
}

int16_t DesktopInterfaceGlobals::fxNameToId(int16_t name) const
{
    if (name >= FX_COUNT)
        return 0;
    if (name >= 0)
        return kDesktopFxIds[name];
    return name;
}
