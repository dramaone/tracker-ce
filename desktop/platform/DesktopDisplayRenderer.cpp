#include "DesktopDisplayRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <array>
#include <vector>

namespace
{
constexpr uint32_t kClearColorRgb = 2;
constexpr uint32_t kColorRgb = 4;
constexpr uint32_t kLineWidth = 14;
constexpr uint32_t kBitmapHandle = 5, kBitmapSource = 1, kBitmapLayout = 7;
constexpr uint32_t kBitmapSize = 8, kCell = 6;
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

const std::vector<uint32_t>& DesktopDisplayRenderer::render(const std::vector<uint32_t>& list, const std::vector<uint8_t>& ramG)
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
    struct Bitmap { uint32_t source=0; uint16_t stride=0, layoutHeight=0, width=0, height=0; uint8_t format=0; };
    std::array<Bitmap, 32> bitmaps{};
    uint8_t activeHandle=0, activeCell=0;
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

    auto drawBitmap = [&](int x, int y, uint8_t handle, uint8_t cell)
    {
        if (handle >= bitmaps.size()) return;
        const auto& bm=bitmaps[handle];
        if (!bm.width || !bm.height || !bm.stride || bm.source >= ramG.size()) return;
        const size_t cellBytes=static_cast<size_t>(bm.stride)*bm.layoutHeight;
        const size_t base=static_cast<size_t>(bm.source)+cellBytes*cell;
        for (int py=0; py<bm.height; ++py) for (int px=0; px<bm.width; ++px)
        {
            const size_t row=base+static_cast<size_t>(py)*bm.stride;
            uint32_t sample=0;
            if (bm.format==3 || bm.format==18) { if(row+px>=ramG.size()) continue; sample=ramG[row+px]; }
            else if (bm.format==2) { const size_t at=row+static_cast<size_t>(px)/2; if(at>=ramG.size()) continue; const uint8_t b=ramG[at]; sample=((px&1)?(b&15u):(b>>4u))*17u; }
            else if (bm.format==7) { const size_t at=row+static_cast<size_t>(px)*2; if(at+1>=ramG.size()) continue; const uint16_t v=static_cast<uint16_t>(ramG[at]|(ramG[at+1]<<8u)); sample=0xff000000u|(((v>>11u)&31u)*255u/31u<<16u)|(((v>>5u)&63u)*255u/63u<<8u)|((v&31u)*255u/31u); }
            else if (bm.format==4) { const size_t at=row+static_cast<size_t>(px); if(at>=ramG.size()) continue; const uint8_t v=ramG[at]; sample=0xff000000u|(((v>>5u)&7u)*255u/7u<<16u)|(((v>>2u)&7u)*255u/7u<<8u)|((v&3u)*85u); }
            else continue;
            const uint8_t savedAlpha=alpha; const uint32_t savedColor=color;
            if (bm.format==2) { alpha=static_cast<uint8_t>(sample); color=0xffffffffu; }
            else if (bm.format==3 || bm.format==18) { alpha=savedAlpha; color=0xff000000u|(sample<<16u)|(sample<<8u)|sample; }
            else { alpha=savedAlpha; color=sample; }
            putPixel(x+px,y+py);
            alpha=savedAlpha; color=savedColor;
        }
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
            if (primitive==kPrimitiveBitmap) drawBitmap(x/16,y/16,activeHandle,activeCell); else vertices.push_back({x / 16.0f, y / 16.0f});
            continue;
        }
        if (tag == 0x80000000u)
        {
            const int x=static_cast<int>((word>>21u)&0x1ffu), y=static_cast<int>((word>>12u)&0x1ffu);
            if (primitive==kPrimitiveBitmap) drawBitmap(x,y,static_cast<uint8_t>((word>>7u)&31u),static_cast<uint8_t>(word&127u));
            else vertices.push_back({static_cast<float>(x),static_cast<float>(y)});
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
            case kBitmapHandle: activeHandle=static_cast<uint8_t>(word&31u); break;
            case kCell: activeCell=static_cast<uint8_t>(word&127u); break;
            case kBitmapSource: bitmaps[activeHandle].source=word&0x3fffffu; break;
            case kBitmapLayout:
                bitmaps[activeHandle].format=static_cast<uint8_t>((word>>19u)&31u);
                bitmaps[activeHandle].stride=static_cast<uint16_t>((word>>9u)&1023u);
                bitmaps[activeHandle].layoutHeight=static_cast<uint16_t>(word&511u); break;
            case kBitmapSize:
                bitmaps[activeHandle].width=static_cast<uint16_t>((word>>9u)&511u);
                bitmaps[activeHandle].height=static_cast<uint16_t>(word&511u); break;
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
