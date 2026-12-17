#pragma once

#include "FixedBlockAudioBridge.h"
#include "Tracker.h"

#include <algorithm>
#include <cstdint>

namespace drama1
{

// Adapter used as FixedBlockAudioBridge::EngineCallback.
// TrackerImpl::updateAudioBuffers() advances the tracker sequencer, updates
// the firmware engine, and renders the connected AudioStream graph.
inline void renderTrackerFirmwareBlock(void* context,
                                       std::int16_t* outputLeft,
                                       std::int16_t* outputRight,
                                       int sampleCount)
{
    if (outputLeft == nullptr || outputRight == nullptr || sampleCount <= 0)
    {
        return;
    }

    auto* tracker = static_cast<Tracker*>(context);
    if (tracker == nullptr)
    {
        std::fill_n(outputLeft, sampleCount, std::int16_t{0});
        std::fill_n(outputRight, sampleCount, std::int16_t{0});
        return;
    }

    // The firmware AudioStream graph is fixed at 128 samples per block.
    if (sampleCount != desktop::FixedBlockAudioBridge::kEngineBlockSize)
    {
        std::fill_n(outputLeft, sampleCount, std::int16_t{0});
        std::fill_n(outputRight, sampleCount, std::int16_t{0});
        return;
    }

    tracker->updateAudioBuffers(outputLeft, outputRight, sampleCount);
}

} // namespace drama1
