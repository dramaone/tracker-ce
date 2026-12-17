#include "FixedBlockAudioBridge.h"

#include <algorithm>
#include <cmath>

namespace drama1::desktop
{
namespace
{
float toHostFloat(double sample) noexcept
{
    return static_cast<float>(sample * (1.0 / 32768.0));
}
} // namespace

void FixedBlockAudioBridge::prepare(double engineSampleRate,
                                    double hostSampleRate) noexcept
{
    if (!std::isfinite(engineSampleRate) || engineSampleRate <= 0.0)
        engineSampleRate = kDefaultEngineSampleRate;
    if (!std::isfinite(hostSampleRate) || hostSampleRate <= 0.0)
        hostSampleRate = engineSampleRate;

    sourceStep_ = engineSampleRate / hostSampleRate;
    reset();
}

void FixedBlockAudioBridge::reset() noexcept
{
    ringLeft_.fill(0);
    ringRight_.fill(0);
    engineLeft_.fill(0);
    engineRight_.fill(0);
    generatedFrames_ = 0;
    sourcePosition_ = 0.0;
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

    for (std::size_t i = 0; i < kEngineBlockSize; ++i)
    {
        const auto slot = static_cast<std::size_t>(
          (generatedFrames_ + i) % static_cast<std::uint64_t>(kRingSize));
        ringLeft_[slot] = engineLeft_[i];
        ringRight_[slot] = engineRight_[i];
    }
    generatedFrames_ += kEngineBlockSize;
    return true;
}

bool FixedBlockAudioBridge::ensureFrameAvailable(std::uint64_t frame,
                                                 EngineCallback engineCallback,
                                                 void* context) noexcept
{
    while (generatedFrames_ <= frame)
    {
        if (!renderBlock(engineCallback, context))
            return false;
    }
    return true;
}

float FixedBlockAudioBridge::readInterpolated(
  const std::array<std::int16_t, kRingSize>& ring,
  std::uint64_t frame,
  double fraction) const noexcept
{
    const auto first = ring[static_cast<std::size_t>(frame % kRingSize)];
    const auto second = ring[static_cast<std::size_t>((frame + 1) % kRingSize)];
    const double value = static_cast<double>(first) +
                         (static_cast<double>(second) - first) * fraction;
    return toHostFloat(value);
}

void FixedBlockAudioBridge::process(float* outputLeft,
                                    float* outputRight,
                                    std::size_t sampleCount,
                                    EngineCallback engineCallback,
                                    void* context) noexcept
{
    if (outputLeft == nullptr || outputRight == nullptr)
        return;

    for (std::size_t i = 0; i < sampleCount; ++i)
    {
        const auto frame = static_cast<std::uint64_t>(sourcePosition_);
        const double fraction = sourcePosition_ - static_cast<double>(frame);

        // At an exact source-frame boundary the current sample is sufficient.
        // Only request the following frame when interpolation has a non-zero
        // fractional component; this avoids rendering an unnecessary 128-sample
        // firmware block at exact block boundaries.
        const auto lastRequiredFrame = frame + (fraction > 0.0 ? 1U : 0U);
        if (!ensureFrameAvailable(lastRequiredFrame, engineCallback, context))
        {
            std::fill(outputLeft + i, outputLeft + sampleCount, 0.0f);
            std::fill(outputRight + i, outputRight + sampleCount, 0.0f);
            return;
        }

        outputLeft[i] = readInterpolated(ringLeft_, frame, fraction);
        outputRight[i] = readInterpolated(ringRight_, frame, fraction);
        sourcePosition_ += sourceStep_;
    }
}

} // namespace drama1::desktop
