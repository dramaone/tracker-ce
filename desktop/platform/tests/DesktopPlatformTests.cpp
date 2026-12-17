#include "DesktopPlatform.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>

void runDesktopPlatformTests()
{
    DesktopCrcCalculator crc;
    const char* check = "123456789";
    assert(crc.calculate32bitCrc(reinterpret_cast<const uint8_t*>(check), 9) == 0xcbf43926U);

    DesktopConfigManager config;
    uint32_t saved = 0x1234abcdU, loaded = 0;
    config.writeData(16, &saved, sizeof(saved));
    assert(config.readData(16, &loaded, sizeof(loaded)));
    assert(loaded == saved);
    assert(!config.readData(-1, &loaded, sizeof(loaded)));

    DesktopPlatform platform(std::filesystem::temp_directory_path() / "drama1_platform_test");
    assert(platform.getTimer() != nullptr);
    assert(platform.getCodecAudio() != nullptr);
    assert(platform.getRadio() != nullptr);
    assert(platform.getUsb() != nullptr);
    assert(platform.getFileSystem() != nullptr);
    assert(platform.getConfigManager() != nullptr);
    assert(platform.getCrcCalculator() != nullptr);
    assert(platform.getUartMidi() == nullptr);
}
