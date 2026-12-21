#include "DesktopDisplayRenderer.h"

#include <cassert>
#include <cstdint>
#include <vector>

void runDesktopDisplayRendererTests()
{
    DesktopDisplayRenderer renderer;
    const std::vector<uint32_t> list = {
        0x02000000u | (0u << 16u) | (0u << 8u) | 0u, // CLEAR_COLOR_RGB black
        0x26000007u, // CLEAR colour
        0x04ff0000u, // COLOR_RGB red
        0x1f000009u, // BEGIN RECTS
        0x40000000u | (16u << 15u) | 16u, // VERTEX2F (1,1)
        0x40000000u | (80u << 15u) | 80u, // VERTEX2F (5,5)
        0x21000000u, // END
        0u
    };
    const std::vector<uint8_t> ramG = { 0x7fu, 0x00u, 0x00u, 0x7fu };\n    const auto& pixels = renderer.render(list, ramG);
    assert(pixels.size() == static_cast<size_t>(DesktopDisplayRenderer::kWidth * DesktopDisplayRenderer::kHeight));
    assert(pixels[2 * DesktopDisplayRenderer::kWidth + 2] == 0xffff0000u);
    assert(pixels[10 * DesktopDisplayRenderer::kWidth + 10] == 0xff000000u);

    const std::vector<uint32_t> bitmapList = {
        0x02000000u, 0x26000004u, 0x04ffffffu,
        0x05000000u, // BITMAP_HANDLE 0
        0x01000000u, // BITMAP_SOURCE 0
        0x07000000u | (3u << 19u) | (1u << 9u) | 1u, // L8, stride 1, height 1
        0x08000000u | (1u << 9u) | 1u, // 1x1
        0x1f000001u, // BEGIN BITMAPS
        0x80000000u, // VERTEX2II at 0,0 handle 0 cell 0
        0x21000000u, 0u
    };
    const auto& bitmapPixels = renderer.render(bitmapList, ramG);
    assert(bitmapPixels[0] == 0xff7f7f7fu);
}
