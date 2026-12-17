#include "TrackerAudioCallback.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <type_traits>

namespace
{
class FakeTracker final : public Tracker
{
  public:
    void init(Platform*) override {}
    void update() override {}
    void updateAudioBuffers(void* left, void* right, int length) override
    {
        ++calls;
        auto* l = static_cast<std::int16_t*>(left);
        auto* r = static_cast<std::int16_t*>(right);
        for (int i = 0; i < length; ++i)
        {
            l[i] = static_cast<std::int16_t>(i + 10);
            r[i] = static_cast<std::int16_t>(-i - 10);
        }
    }
    void updateInputAudioBuffers(void*, void*, int) override {}
    void (*getStartDisplayFunc())(Platform*) override { return nullptr; }
    Platform* getPlatform() override { return nullptr; }

    int calls = 0;
};
} // namespace

static_assert(std::is_same_v<decltype(&drama1::renderTrackerFirmwareBlock),
                             drama1::desktop::FixedBlockAudioBridge::EngineCallback>);

void runTrackerAudioCallbackTests()
{
    FakeTracker tracker;
    std::int16_t left[128]{};
    std::int16_t right[128]{};

    drama1::renderTrackerFirmwareBlock(&tracker, left, right, 128);
    assert(tracker.calls == 1);
    assert(left[0] == 10 && left[127] == 137);
    assert(right[0] == -10 && right[127] == -137);

    // Exercise the complete host bridge -> firmware callback route.
    drama1::desktop::FixedBlockAudioBridge bridge;
    bridge.prepare(44117.64706, 44117.64706);
    float hostLeft[64]{};
    float hostRight[64]{};
    bridge.process(hostLeft, hostRight, 64, &drama1::renderTrackerFirmwareBlock, &tracker);
    assert(tracker.calls == 2);
    assert(hostLeft[0] == 10.0f / 32768.0f);
    assert(hostLeft[63] == 73.0f / 32768.0f);
    assert(hostRight[0] == -10.0f / 32768.0f);

    // Wrong block sizes and missing tracker contexts must never leak stale audio.
    for (int i = 0; i < 16; ++i)
    {
        left[i] = 1234;
        right[i] = 1234;
    }
    drama1::renderTrackerFirmwareBlock(&tracker, left, right, 16);
    assert(tracker.calls == 2);
    for (int i = 0; i < 16; ++i)
        assert(left[i] == 0 && right[i] == 0);

    drama1::renderTrackerFirmwareBlock(nullptr, left, right, 16);
    for (int i = 0; i < 16; ++i)
        assert(left[i] == 0 && right[i] == 0);
}
