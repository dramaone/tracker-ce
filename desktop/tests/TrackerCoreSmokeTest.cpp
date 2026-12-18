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

    std::array<int16_t, 128> left{};
    std::array<int16_t, 128> right{};
    tracker->updateAudioBuffers(left.data(), right.data(), 128);
    tracker->update();

    return 0;
}
