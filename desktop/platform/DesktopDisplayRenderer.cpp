#include "DesktopDisplayRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace
{
constexpr uint32_t kClearColorRgb = 2;
constexpr uint32_t kColorRgb = 4;
constexpr uint32_t kLineWidth = 14;
constexpr uint32_t kClearColorA = 15;
constexpr uint32_t kColorA = 16;
constexpr uint32_t kScissorXy = 27;
constexpr uint32_t kScissorSize = 28;
constexpr uint32_t kBegin = 31;
constexpr uint32_t kEnd = 33;
constexpr uint32_t kClear = 38;
constexpr int kPrimitiveBitmap = 1;
constexpr int kPrimitiveLines = 3;
constexpr int kPrimitiveLineStrip = 4;
constexpr int kPrimitiveRects = 9;

struct Point { float x = 0.0f, y = 0.0f; };

int signExtend15(uint32_t value)
{
    value &= 0x7fffu;
    return (value & 0x4000u) ? static_cast<int>(value) - 0x8000 : static_cast<int>(value);
}
}

DesktopDisplayRenderer::DesktopDisplayRenderer()
    : pixels_(static_cast<size_t>(kWidth) * kHeight, 0xff000000u)
{
}

const std::vector<uint32_t>& DesktopDisplayRenderer::render(const std::vector<uint32_t>& list)
{
    uint8_t red = 0, green = 0, blue = 0, alpha = 255;
    uint32_t clearColor = 0xff000000u;
    uint32_t color = 0xffffffffu;
    int primitive = -1;
    float lineWidth = 1.0f;
    int clipLeft = 0, clipTop = 0, clipRight = kWidth, clipBottom = kHeight;
    struct Saved { uint32_t color; uint8_t alpha; float lineWidth; int l,t,r,b; };
    std::vector<Saved> stack;
    std::vector<Point> vertices;

    auto putPixel = [&](int x, int y)
    {
        if (x < clipLeft || x >= clipRight || y < clipTop || y >= clipBottom ||
            x < 0 || x >= kWidth || y < 0 || y >= kHeight)
            return;
        uint32_t& dst = pixels_[static_cast<size_t>(y) * kWidth + x];
        if (alpha == 255) { dst = color | 0xff000000u; return; }
        const unsigned a = alpha, inv = 255u - a;
        const unsigned sr = (color >> 16u) & 255u, sg = (color >> 8u) & 255u, sb = color & 255u;
        const unsigned dr = (dst >> 16u) & 255u, dg = (dst >> 8u) & 255u, db = dst & 255u;
        dst = 0xff000000u | (((sr*a + dr*inv)/255u) << 16u) |
              (((sg*a + dg*inv)/255u) << 8u) | ((sb*a + db*inv)/255u);
    };
    auto drawRect = [&](Point a, Point b)
    {
        int x0 = static_cast<int>(std::floor(std::min(a.x,b.x)));
        int x1 = static_cast<int>(std::ceil(std::max(a.x,b.x)));
        int y0 = static_cast<int>(std::floor(std::min(a.y,b.y)));
        int y1 = static_cast<int>(std::ceil(std::max(a.y,b.y)));
        for (int y=y0; y<y1; ++y) for (int x=x0; x<x1; ++x) putPixel(x,y);
    };
    auto drawLine = [&](Point a, Point b)
    {
        const float dx=b.x-a.x, dy=b.y-a.y;
        const int steps=std::max(1, static_cast<int>(std::ceil(std::max(std::abs(dx),std::abs(dy)))));
        const int radius=std::max(0, static_cast<int>(std::ceil(lineWidth/16.0f))-1)/2;
        for (int i=0; i<=steps; ++i)
        {
            const float t=static_cast<float>(i)/steps;
            const int x=static_cast<int>(std::lround(a.x+dx*t));
            const int y=static_cast<int>(std::lround(a.y+dy*t));
            for(int oy=-radius;oy<=radius;++oy) for(int ox=-radius;ox<=radius;++ox) putPixel(x+ox,y+oy);
        }
    };

    for (uint32_t word : list)
    {
        const uint32_t tag = word & 0xc0000000u;
        if (tag == 0x40000000u)
        {
            const int x = signExtend15((word >> 15u) & 0x7fffu);
            const int y = signExtend15(word & 0x7fffu);
            vertices.push_back({x / 16.0f, y / 16.0f});
            continue;
        }
        if (tag == 0x80000000u)
        {
            vertices.push_back({static_cast<float>((word >> 21u) & 0x1ffu),
                                static_cast<float>((word >> 12u) & 0x1ffu)});
            continue;
        }

        const uint32_t op = word >> 24u;
        switch (op)
        {
            case kClearColorRgb:
                red=static_cast<uint8_t>(word>>16u); green=static_cast<uint8_t>(word>>8u);
                blue=static_cast<uint8_t>(word); clearColor=0xff000000u|(red<<16u)|(green<<8u)|blue; break;
            case kColorRgb:
                color=0xff000000u|((word>>16u)&255u)<<16u|((word>>8u)&255u)<<8u|(word&255u); break;
            case kClearColorA: alpha=static_cast<uint8_t>(word); clearColor=(clearColor&0x00ffffffu)|(static_cast<uint32_t>(alpha)<<24u); break;
            case kColorA: alpha=static_cast<uint8_t>(word); break;
            case kLineWidth: lineWidth=static_cast<float>(word&0xfffu); break;
            case kScissorXy:
                clipLeft=static_cast<int>((word>>11u)&0x7ffu); clipTop=static_cast<int>(word&0x7ffu); break;
            case kScissorSize:
                clipRight=std::min(kWidth,clipLeft+static_cast<int>((word>>12u)&0x3ffu));
                clipBottom=std::min(kHeight,clipTop+static_cast<int>(word&0xfffu)); break;
            case kBegin: primitive=static_cast<int>(word&15u); vertices.clear(); break;
            case kEnd:
                if (primitive==kPrimitiveRects)
                    for(size_t i=1;i<vertices.size();i+=2) drawRect(vertices[i-1],vertices[i]);
                else if (primitive==kPrimitiveLines)
                    for(size_t i=1;i<vertices.size();i+=2) drawLine(vertices[i-1],vertices[i]);
                else if (primitive==kPrimitiveLineStrip)
                    for(size_t i=1;i<vertices.size();++i) drawLine(vertices[i-1],vertices[i]);
                primitive=-1; vertices.clear(); break;
            case kClear:
                if (word&4u) std::fill(pixels_.begin(),pixels_.end(),clearColor);
                break;
            case 34: stack.push_back({color,alpha,lineWidth,clipLeft,clipTop,clipRight,clipBottom}); break;
            case 35:
                if(!stack.empty()) { const auto s=stack.back(); stack.pop_back(); color=s.color; alpha=s.alpha;
                    lineWidth=s.lineWidth; clipLeft=s.l; clipTop=s.t; clipRight=s.r; clipBottom=s.b; }
                break;
            default: break; // DISPLAY, bitmap state and unsupported widgets are harmless here.
        }
    }
    return pixels_;
}
