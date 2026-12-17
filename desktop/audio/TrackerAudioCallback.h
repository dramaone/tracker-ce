#pragma once

#include "FixedBlockAudioBridge.h"
#include "Tracker.h"

#include <cstdint>

namespace drama1
{

// Adapter used as FixedBlockAudioBridge::EngineCallback.
// TrackerImpl::updateAudioBuffers() is the real firmware entry point: it
// advances the tracker sequencer, updates the firmware engine, and renders
// the connected AudioStream graph into the supplied signed-16-bit buffers.
inline void renderTrackerFirmwareBlock(void* context,
                                       std::int16_t* outputLeft,
                                       std::int16_t* outputRight,
                                       int sampleCount)
{
    auto* tracker = static_cast<Tracker*>(context);
    if (tracker == nullptr || outputLeft == nullptr || outputRight == nullptr)
    {
        return;
    }

    // The firmware AudioStream graph is fixed at 128 samples per block.
    if (sampleCount != FixedBlockAudioBridge::kEngineBlockSize)
    {
        for (int i = 0; i < sampleCount; ++i)
        {
            outputLeft[i] = 0;
            outputRight[i] = 0;
        }
        return;
    }

    tracker->updateAudioBuffers(outputLeft, outputRight, sampleCount);
}

} // namespace drama1
