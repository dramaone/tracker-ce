#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace drama1::desktop
{

// Adapts the firmware's fixed 128-sample signed-16-bit audio callback to a
// variable-size floating-point plugin callback, including sample-rate conversion.
class FixedBlockAudioBridge
{
  public:
    static constexpr std::size_t kEngineBlockSize = 128;
    static constexpr double kDefaultEngineSampleRate = 44117.64706;

    using EngineCallback = void (*)(void* context,
                                   std::int16_t* left,
                                   std::int16_t* right,
                                   int sampleCount);

    // Configure before audio starts. reset() clears stream history.
    void prepare(double engineSampleRate, double hostSampleRate) noexcept;
    void reset() noexcept;

    void process(float* outputLeft,
                 float* outputRight,
                 std::size_t sampleCount,
                 EngineCallback engineCallback,
                 void* context) noexcept;

  private:
    static constexpr std::size_t kRingSize = 512;

    bool renderBlock(EngineCallback engineCallback, void* context) noexcept;
    bool ensureFrameAvailable(std::uint64_t frame,
                             EngineCallback engineCallback,
                             void* context) noexcept;
    float readInterpolated(const std::array<std::int16_t, kRingSize>& ring,
                           std::uint64_t frame,
                           double fraction) const noexcept;

    std::array<std::int16_t, kRingSize> ringLeft_{};
    std::array<std::int16_t, kRingSize> ringRight_{};
    std::array<std::int16_t, kEngineBlockSize> engineLeft_{};
    std::array<std::int16_t, kEngineBlockSize> engineRight_{};
    std::uint64_t generatedFrames_ = 0;
    double sourcePosition_ = 0.0;
    double sourceStep_ = 1.0;
};

} // namespace drama1::desktop
