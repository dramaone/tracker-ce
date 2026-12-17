#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace drama1::desktop
{

// Bridges a variable-size floating-point host callback to the firmware audio
// engine's fixed 128-sample, signed-16-bit output callback.
//
// The engine callback must fill both complete 128-sample buffers. This bridge
// retains unused samples between host callbacks, so a host block size that is
// not a multiple of 128 never makes the tracker run ahead or discard audio.
//
// Call process() only from the host audio thread. Call reset() while audio is
// stopped (for example from the host's prepareToPlay equivalent).
class FixedBlockAudioBridge
{
  public:
    static constexpr std::size_t kEngineBlockSize = 128;

    using EngineCallback = void (*)(void* context,
                                   std::int16_t* left,
                                   std::int16_t* right,
                                   int sampleCount);

    void reset() noexcept;

    void process(float* outputLeft,
                 float* outputRight,
                 std::size_t sampleCount,
                 EngineCallback engineCallback,
                 void* context) noexcept;

  private:
    bool renderBlock(EngineCallback engineCallback, void* context) noexcept;

    std::array<std::int16_t, kEngineBlockSize> engineLeft_{};
    std::array<std::int16_t, kEngineBlockSize> engineRight_{};
    std::size_t pendingOffset_ = 0;
    std::size_t pendingCount_ = 0;
};

} // namespace drama1::desktop
