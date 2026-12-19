#include "DesktopPlatform.h"
#include "TrackerImpl.h"

#include <array>
#include <cstdint>
#include <filesystem>

int main()
{
    const auto sampleRoot = std::filesystem::temp_directory_path() / "DRAMA1-core-smoke";
    std::filesystem::create_directories(sampleRoot);

    DesktopPlatform platform(sampleRoot);
    TrackerImpl* tracker = TrackerImpl::getInstance();
    tracker->initDesktop(&platform);
    tracker->update();

    // Use a non-zero sentinel so this smoke test verifies that the firmware
    // renderer actually writes every output sample, even when the result is
    // silence. A zero-initialised buffer would hide a callback that did nothing.
    constexpr int16_t untouched = 0x5A5A;
    std::array<int16_t, 128> left{};
    std::array<int16_t, 128> right{};

    for (int block = 0; block < 2; ++block)
    {
        left.fill(untouched);
        right.fill(untouched);

        tracker->updateAudioBuffers(left.data(), right.data(), 128);

        for (std::size_t i = 0; i < left.size(); ++i)
        {
            if (left[i] == untouched || right[i] == untouched)
                return 2;
        }

        tracker->update();
    }

    return 0;
}
