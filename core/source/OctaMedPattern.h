#pragma once

#include "mtSequencer.h"

#include <stdint.h>

// Compact, fixed-capacity native OctaMED pattern model for the four-channel
// OctaMED Pro workflow being imported. This is editing data, not a serialized
// Tracker pattern and not the sequencer's real-time playback buffer.
struct OctaMedPattern
{
    static constexpr uint8_t kChannelCount = 4;
    static constexpr uint8_t kRowCount = 128;

    struct Step
    {
        int8_t note;
        uint8_t instrument;
        int8_t volume;
        struct Fx
        {
            uint8_t type;
            uint8_t value;
        } fx[Sequencer::kStepFxSlots];
    };

    float tempo;
    float swing;
    uint8_t length; // Number of active rows: 1..128.
    Step channel[kChannelCount][kRowCount];
};

static_assert(sizeof(OctaMedPattern::Step) == 7,
              "OctaMED step storage must remain compact (7 bytes)");
static_assert(sizeof(OctaMedPattern::channel) == 4 * 128 * 7,
              "OctaMED four-channel step grid must remain fixed-capacity");

// Reset every field to a safe, empty pattern. Call this before editing a new
// pattern; the structure intentionally has no dynamic allocation.
void resetOctamedPattern(OctaMedPattern& pattern);

// Validate model metadata and step values before translation.
bool isValidOctamedPattern(const OctaMedPattern& pattern);

// Translate four OctaMED audio channels into Tracker sample tracks 0..3.
// Tracker tracks 4..7 and all MIDI tracks are explicitly left empty.
// The destination is caller-owned and must not alias stock workspace patterns
// or the pattern-editor clipboard.
bool translateOctamedPattern(const OctaMedPattern& source,
                             Sequencer::strPattern& destination);
