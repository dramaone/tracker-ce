#include "DesktopPlatform.h"
#include "TrackerImpl.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <cstdio>

int main()
{
    const auto sampleRoot = std::filesystem::temp_directory_path() / "DRAMA1-core-smoke";
    std::filesystem::create_directories(sampleRoot);

    std::puts("core: platform"); std::fflush(stdout);
    DesktopPlatform platform(sampleRoot);
    std::puts("core: getInstance"); std::fflush(stdout);
    TrackerImpl* tracker = TrackerImpl::getInstance();
    std::puts("core: initDesktop"); std::fflush(stdout);
    tracker->initDesktop(&platform);
    std::puts("core: initDesktop done"); std::fflush(stdout);
    std::puts("core: update"); std::fflush(stdout);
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

        std::puts("core: audio"); std::fflush(stdout);
        tracker->updateAudioBuffers(left.data(), right.data(), 128);
        std::puts("core: audio done"); std::fflush(stdout);

        for (std::size_t i = 0; i < left.size(); ++i)
        {
            if (left[i] == untouched || right[i] == untouched)
                return 2;
        }

        std::puts("core: update loop"); std::fflush(stdout);
        tracker->update();
    }

    return 0;
}
