#pragma once

#include <cstdint>
#include <vector>

// Small software rasteriser for the FT81x display-list subset emitted by the
// original Tracker UI. Coordinates and colours remain in firmware units.
class DesktopDisplayRenderer
{
public:
    static constexpr int kWidth = 800;
    static constexpr int kHeight = 480;

    DesktopDisplayRenderer();

    // Returns an opaque ARGB framebuffer (800 x 480 pixels).
    const std::vector<uint32_t>& render(const std::vector<uint32_t>& displayList,
                                       const std::vector<uint8_t>& ramG);
    const std::vector<uint32_t>& pixels() const noexcept { return pixels_; }

private:
    std::vector<uint32_t> pixels_;
};
