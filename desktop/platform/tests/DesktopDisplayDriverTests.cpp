#include "DesktopDisplayDriver.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <cstring>

void runDesktopDisplayDriverTests()
{
    DesktopDisplayDriver driver;
    const uint8_t asset[] = { 1, 2, 3, 4, 5, 6 };
    driver.writeDataRAMG(asset, sizeof(asset), 32);
    uint8_t restored[sizeof(asset)]{};
    driver.readDataRAMG(restored, sizeof(restored), 32);
    assert(std::memcmp(asset, restored, sizeof(asset)) == 0);

    driver.beginCoProList();
    driver.WriteData32(0xffffff00u); // CMD_DLSTART
    driver.IncCMDOffset(4);
    driver.WriteData32(0x02010203u); // CLEAR_COLOR_RGB
    driver.IncCMDOffset(4);
    driver.WriteData32(0x26000007u); // CLEAR
    driver.IncCMDOffset(4);
    driver.WriteData32(0u); // DISPLAY
    driver.IncCMDOffset(4);
    driver.WriteData32(0xffffff01u); // CMD_SWAP
    driver.IncCMDOffset(4);
    driver.endCoProList();

    const auto list = driver.copyDisplayList();
    assert(list.size() == 3);
    assert(list[0] == 0x02010203u);
    assert(list[1] == 0x26000007u);
    assert(list[2] == 0u);
    assert(driver.frameSerial() == 1u);
    assert(driver.isCoProEmpty() != 0u);
}
