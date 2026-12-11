#include "OctaMedPlaybackOwner.h"

bool OctaMedPlaybackOwner::prepare(Sequencer& targetSequencer,
                                   const OctaMedPattern& source,
                                   Sequencer::strPattern& targetPlaybackBuffer)
{
    if (isPrepared())
        return false;

    if (!translateOctamedPattern(source, targetPlaybackBuffer))
        return false;

    if (!targetSequencer.setPlaybackPatternOverride(&targetPlaybackBuffer))
        return false;

    if (!targetSequencer.activatePlaybackPatternOverride())
    {
        targetSequencer.clearPlaybackPatternOverride();
        return false;
    }

    sequencer = &targetSequencer;
    playbackBuffer = &targetPlaybackBuffer;
    return true;
}

bool OctaMedPlaybackOwner::start(uint8_t fromRow)
{
    if (!isPrepared())
        return false;

    // The normal sequencer stop path releases active override ownership but
    // keeps the registered pointer. Re-activate it before a subsequent run.
    if (!sequencer->isPlaybackPatternOverrideActive() &&
        !sequencer->activatePlaybackPatternOverride())
    {
        return false;
    }

    return sequencer->startPlaybackPatternOverride(fromRow);
}

bool OctaMedPlaybackOwner::stop()
{
    if (!isPrepared() || !sequencer->isPlaybackPatternOverrideActive())
        return false;

    return sequencer->stopPlaybackPatternOverride();
}

bool OctaMedPlaybackOwner::release()
{
    if (!isPrepared())
        return false;

    if (!sequencer->clearPlaybackPatternOverride())
        return false;

    sequencer = nullptr;
    playbackBuffer = nullptr;
    return true;
}
