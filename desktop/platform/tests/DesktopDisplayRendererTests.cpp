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
    const auto& pixels = renderer.render(list);
    assert(pixels.size() == static_cast<size_t>(DesktopDisplayRenderer::kWidth * DesktopDisplayRenderer::kHeight));
    assert(pixels[2 * DesktopDisplayRenderer::kWidth + 2] == 0xffff0000u);
    assert(pixels[10 * DesktopDisplayRenderer::kWidth + 10] == 0xff000000u);
}
