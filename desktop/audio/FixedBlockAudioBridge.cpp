#include "FixedBlockAudioBridge.h"

#include <algorithm>

namespace drama1::desktop
{
namespace
{
float toHostFloat(std::int16_t sample) noexcept
{
    // Use 32768 so -32768 maps exactly to -1.0f.
    return static_cast<float>(sample) * (1.0f / 32768.0f);
}
} // namespace

void FixedBlockAudioBridge::reset() noexcept
{
    engineLeft_.fill(0);
    engineRight_.fill(0);
    pendingOffset_ = 0;
    pendingCount_ = 0;
}

bool FixedBlockAudioBridge::renderBlock(EngineCallback engineCallback,
                                        void* context) noexcept
{
    if (engineCallback == nullptr)
        return false;

    engineCallback(context,
                   engineLeft_.data(),
                   engineRight_.data(),
                   static_cast<int>(kEngineBlockSize));

    pendingOffset_ = 0;
    pendingCount_ = kEngineBlockSize;
    return true;
}

void FixedBlockAudioBridge::process(float* outputLeft,
                                    float* outputRight,
                                    std::size_t sampleCount,
                                    EngineCallback engineCallback,
                                    void* context) noexcept
{
    if (outputLeft == nullptr || outputRight == nullptr)
        return;

    std::size_t written = 0;
    while (written < sampleCount)
    {
        if (pendingCount_ == 0 && !renderBlock(engineCallback, context))
        {
            std::fill(outputLeft + written, outputLeft + sampleCount, 0.0f);
            std::fill(outputRight + written, outputRight + sampleCount, 0.0f);
            return;
        }

        const auto available = pendingCount_;
        const auto requested = sampleCount - written;
        const auto count = std::min(available, requested);

        for (std::size_t i = 0; i < count; ++i)
        {
            const auto sourceIndex = pendingOffset_ + i;
            outputLeft[written + i] = toHostFloat(engineLeft_[sourceIndex]);
            outputRight[written + i] = toHostFloat(engineRight_[sourceIndex]);
        }

        written += count;
        pendingOffset_ += count;
        pendingCount_ -= count;
    }
}

} // namespace drama1::desktop
