#include "DesktopDisplayDriver.h"
#include "DesktopDisplayRenderer.h"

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
    const uint32_t vertex2f = 0x40000000u | (160u << 15u) | 320u;
    driver.WriteData32(vertex2f); // VERTEX2F (10, 20)
    driver.IncCMDOffset(4);
    const uint32_t vertex2ii = 0x80000000u | (10u << 21u) | (20u << 12u);
    driver.WriteData32(vertex2ii); // VERTEX2II (10, 20)
    driver.IncCMDOffset(4);
    driver.WriteData32(0u); // DISPLAY
    driver.IncCMDOffset(4);
    driver.WriteData32(0xffffff01u); // CMD_SWAP
    driver.IncCMDOffset(4);
    driver.endCoProList();

    const auto list = driver.copyDisplayList();
    assert(list.size() == 5);
    assert(list[0] == 0x02010203u);
    assert(list[1] == 0x26000007u);
    assert(list[2] == vertex2f);
    assert(list[3] == vertex2ii);
    assert(list[4] == 0u);
    assert(driver.frameSerial() == 1u);
    assert(driver.isCoProEmpty() != 0u);

    // Firmware display controls stage each refresh step in RAM_DL, copy it to
    // RAM_G, then append those fragments into the final frame.
    DesktopDisplayDriver stagedDriver;
    stagedDriver.beginCoProList();
    stagedDriver.WriteData32(0xffffff00u); stagedDriver.IncCMDOffset(4);
    stagedDriver.WriteData32(0x02010203u); stagedDriver.IncCMDOffset(4);
    stagedDriver.WriteData32(0u); stagedDriver.IncCMDOffset(4);
    stagedDriver.endCoProList();
    stagedDriver.beginCoProList();
    stagedDriver.WriteData32(0xffffff1du); stagedDriver.IncCMDOffset(4); // CMD_MEMCPY
    stagedDriver.WriteData32(64u); stagedDriver.IncCMDOffset(4);
    stagedDriver.WriteData32(0x300000u); stagedDriver.IncCMDOffset(4); // RAM_DL
    stagedDriver.WriteData32(8u); stagedDriver.IncCMDOffset(4);
    stagedDriver.endCoProList();
    const auto stagedBytes = stagedDriver.copyRamG(64u, 8u);
    assert(stagedBytes.size() == 8u);
    uint32_t stagedWord = 0;
    std::memcpy(&stagedWord, stagedBytes.data(), sizeof(stagedWord));
    assert(stagedWord == 0x02010203u);
    stagedDriver.beginCoProList();
    stagedDriver.WriteData32(0xffffff00u); stagedDriver.IncCMDOffset(4);
    stagedDriver.WriteData32(0xffffff3eu); stagedDriver.IncCMDOffset(4); // CMD_APPEND
    stagedDriver.WriteData32(64u); stagedDriver.IncCMDOffset(4);
    stagedDriver.WriteData32(8u); stagedDriver.IncCMDOffset(4);
    stagedDriver.endCoProList();
    const auto appended = stagedDriver.copyDisplayList();
    assert(appended.size() == 2u && appended[0] == 0x02010203u && appended[1] == 0u);

    // The firmware's CMD_TEXT path must expand using its own RAM_G font data.
    DesktopDisplayDriver textDriver;
    std::vector<uint8_t> fontData(149u, 0u);
    fontData[65] = 1u;       // 'A' advance width
    fontData[128] = 2u;      // L4 glyph format
    fontData[132] = 1u;      // one byte per glyph row
    fontData[136] = 1u;      // glyph bitmap width
    fontData[140] = 1u;      // glyph bitmap height
    fontData[148] = 0xf0u;   // one opaque L4 glyph pixel
    textDriver.writeFontRAMG(fontData.data(), static_cast<uint32_t>(fontData.size()), 0u);
    textDriver.beginCoProList();
    textDriver.WriteData32(0xffffff00u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(0x05000001u); textDriver.IncCMDOffset(4); // bitmap handle 1
    textDriver.WriteData32(0x01000094u); textDriver.IncCMDOffset(4); // bitmap source 148
    textDriver.WriteData32(0x07000000u | (2u << 19u) | (1u << 9u) | 1u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(0x08000000u | (1u << 9u) | 1u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(0xffffff9bu); textDriver.IncCMDOffset(4); // CMD_SETFONT2
    textDriver.WriteData32(1u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(0u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(65u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(0xffffff2cu); textDriver.IncCMDOffset(4); // CMD_TEXT
    textDriver.WriteData32(4u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(5u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(1u); textDriver.IncCMDOffset(4);
    textDriver.WriteData32(0u); textDriver.IncCMDOffset(4);
    assert(textDriver.sendString("A", 1u) != 0u);
    textDriver.endCoProList();

    DesktopDisplayRenderer textRenderer;
    const auto textPixels = textRenderer.render(textDriver.copyDisplayList(),
                                                textDriver.copyRamG(0u, 149u));
    assert(textPixels[5u * DesktopDisplayRenderer::kWidth + 4u] == 0xffffffffu);
}
