#include "FixedBlockAudioBridge.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace
{
struct Ramp
{
    std::int32_t next = 1;
    int blocks = 0;
};

void renderRamp(void* context,
                std::int16_t* left,
                std::int16_t* right,
                int sampleCount)
{
    auto& ramp = *static_cast<Ramp*>(context);
    ++ramp.blocks;
    for (int i = 0; i < sampleCount; ++i)
    {
        const auto value = static_cast<std::int16_t>(ramp.next++);
        left[i] = value;
        right[i] = static_cast<std::int16_t>(-value);
    }
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1.0e-6f;
}
} // namespace

void runTrackerAudioCallbackTests();
void runDesktopFileSystemTests();
void runDesktopPlatformTests();
void runDesktopDisplayDriverTests();
void runDesktopDisplayRendererTests();

int main()
{
    std::puts("bridge: tracker callback"); std::fflush(stdout);
    runTrackerAudioCallbackTests();
    std::puts("bridge: filesystem"); std::fflush(stdout);
    runDesktopFileSystemTests();
    std::puts("bridge: platform"); std::fflush(stdout);
    runDesktopPlatformTests();
    std::puts("bridge: display"); std::fflush(stdout);
    runDesktopDisplayDriverTests();
    std::puts("bridge: display renderer"); std::fflush(stdout);
    runDesktopDisplayRendererTests();
    std::puts("bridge: fixed-block"); std::fflush(stdout);
    using drama1::desktop::FixedBlockAudioBridge;
    FixedBlockAudioBridge bridge;
    Ramp ramp;

    // Host callbacks smaller than the firmware block retain the remaining data.
    bridge.prepare(44117.64706, 44117.64706);
    float left64[64]{};
    float right64[64]{};
    bridge.process(left64, right64, 64, renderRamp, &ramp);
    assert(ramp.blocks == 1);
    assert(near(left64[0], 1.0f / 32768.0f));
    assert(near(left64[63], 64.0f / 32768.0f));
    assert(near(right64[0], -1.0f / 32768.0f));

    bridge.process(left64, right64, 64, renderRamp, &ramp);
    assert(ramp.blocks == 1);
    assert(near(left64[0], 65.0f / 32768.0f));
    assert(near(left64[63], 128.0f / 32768.0f));

    // A different host sample rate is converted, not played at the wrong speed.
    bridge.prepare(44117.64706, 48000.0);
    ramp = {};
    float left128[128]{};
    float right128[128]{};
    bridge.process(left128, right128, 128, renderRamp, &ramp);
    assert(ramp.blocks == 1);
    const double expectedLast = 1.0 + 127.0 * (44117.64706 / 48000.0);
    assert(near(left128[127],
                static_cast<float>(expectedLast / 32768.0)));

    // A non-integral host/engine ratio must remain continuous across callbacks.
    bridge.prepare(44117.64706, 48000.0);
    ramp = {};
    float left31[31]{};
    float right31[31]{};
    bridge.process(left31, right31, 31, renderRamp, &ramp);
    const float after31 = left31[30];
    bridge.process(left31, right31, 31, renderRamp, &ramp);
    const double expectedSecondStart = 1.0 + 31.0 * (44117.64706 / 48000.0);
    assert(near(left31[0], static_cast<float>(expectedSecondStart / 32768.0)));
    assert(left31[0] > after31);

    // A missing engine callback must produce silence rather than stale audio.
    bridge.reset();
    bridge.process(left64, right64, 64, nullptr, nullptr);
    for (int i = 0; i < 64; ++i)
    {
        assert(left64[i] == 0.0f);
        assert(right64[i] == 0.0f);
    }

    return 0;
}
