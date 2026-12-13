#include "OctaMedPattern.h"

#include <string.h>

void resetOctamedPattern(OctaMedPattern& pattern)
{
    pattern.tempo = 130.0f;
    pattern.swing = 50.0f;
    pattern.length = 32;

    for (uint8_t channel = 0; channel < OctaMedPattern::kChannelCount; ++channel)
    {
        for (uint16_t row = 0; row < OctaMedPattern::kRowCount; ++row)
        {
            OctaMedPattern::Step& step = pattern.channel[channel][row];
            step.note = Sequencer::STEP_NOTE_EMPTY;
            step.instrument = 0;
            step.volume = Sequencer::STEP_VELO_DEFAULT;

            for (uint8_t fx = 0; fx < Sequencer::kStepFxSlots; ++fx)
            {
                step.fx[fx].type = 0;
                step.fx[fx].value = 0;
            }
        }
    }
}

bool isValidOctamedPattern(const OctaMedPattern& pattern)
{
    if (pattern.length == 0 || pattern.length > OctaMedPattern::kRowCount)
        return false;

    if (!(pattern.tempo >= Sequencer::MIN_TEMPO && pattern.tempo <= Sequencer::MAX_TEMPO))
        return false;

    if (!(pattern.swing >= 25.0f && pattern.swing <= 75.0f))
        return false;

    for (uint8_t channel = 0; channel < OctaMedPattern::kChannelCount; ++channel)
    {
        for (uint16_t row = 0; row < pattern.length; ++row)
        {
            const OctaMedPattern::Step& step = pattern.channel[channel][row];

            if (step.note < Sequencer::STEP_NOTE_OFF_DEFAULT ||
                step.note > Sequencer::STEP_NOTE_MAX)
                return false;

            // This model targets four OctaMED audio channels backed by
            // Tracker sample instruments. MIDI/synth instruments are excluded.
            if (step.instrument >= kSampleInstrumentsCount)
                return false;

            if (step.volume < Sequencer::STEP_VELO_DEFAULT || step.volume > 127)
                return false;
        }
    }

    return true;
}

bool translateOctamedPattern(const OctaMedPattern& source,
                             Sequencer::strPattern& destination)
{
    if (!isValidOctamedPattern(source))
        return false;

    // Clear the complete runtime pattern first. In particular, Tracker sample
    // tracks 4..7 and all MIDI tracks must never inherit stale channel data.
    memset(&destination, 0, sizeof(destination));
    destination.tempoRezerwa = source.tempo;
    destination.swingRez = source.swing;

    for (uint8_t track = 0; track < kAllTracks; ++track)
    {
        Sequencer::strPattern::strTrack& targetTrack = destination.track[track];
        targetTrack.length = source.length - 1;

        for (uint16_t row = 0; row <= Sequencer::MAXSTEP; ++row)
        {
            Sequencer::strPattern::strTrack::strStep& target = targetTrack.step[row];
            target.note = Sequencer::STEP_NOTE_EMPTY;
            target.instrument = 0;
            target.fx[0].type = 0;
            target.fx[0].value = 0;
            target.fx[1].type = 0;
            target.fx[1].value = 0;
            target.volume = Sequencer::STEP_VELO_DEFAULT;
            target.micromove = -1;

            if (track >= OctaMedPattern::kChannelCount || row >= source.length)
                continue;

            const OctaMedPattern::Step& input = source.channel[track][row];
            target.note = input.note;
            target.instrument = input.instrument;
            target.volume = input.volume;

            for (uint8_t fx = 0; fx < Sequencer::kStepFxSlots; ++fx)
            {
                target.fx[fx].type = input.fx[fx].type;
                target.fx[fx].value = input.fx[fx].value;
            }
        }
    }

    return true;
}
