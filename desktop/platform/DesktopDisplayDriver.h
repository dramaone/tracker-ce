#pragma once

#include "DisplayDriver.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

// Desktop-side FT81x transport. It preserves the firmware's command-stream and
// RAM_G contract; rasterisation is deliberately kept in a separate layer.
class DesktopDisplayDriver final : public DisplayDriver
{
public:
    static constexpr uint32_t kWidth = 800;
    static constexpr uint32_t kHeight = 480;
    static constexpr size_t kRamGSize = 1024u * 1024u;

    DesktopDisplayDriver();

    void setPowerState(bool state) override;
    void setBrightness(int value) override;
    void setRotation(int value) override;
    void getImgProps(uint32_t& addr, uint32_t& width, uint32_t& height) override;
    uint32_t getDisplayListOffset() override;
    void IncCMDOffset(uint16_t value) override;
    void WriteData32(uint32_t data) override;
    void beginCoProList() override;
    void beginCoProListNoCheck() override;
    void endCoProList() override;
    void awaitCoProEmpty() override;
    uint8_t isCoProEmpty() override;
    void writeDataRAMG(const uint8_t* data, uint32_t size, uint32_t address) override;
    void writeFontRAMG(const uint8_t* data, uint32_t size, uint32_t address) override;
    void readDataRAMG(uint8_t* data, uint32_t size, uint32_t address) override;
    void readBackDataRAMG(uint8_t* data, uint32_t size, uint32_t address) override;
    uint8_t sendString(const char* string, uint32_t length) override;
    void writeDataToCMD(const uint8_t* data, uint32_t size) override;
    void initStreamDma(uint16_t, uint16_t, uint16_t, uint8_t*, uint32_t) override {}
    bool updateStreamDma(bool) override { return false; }
    void stopStreamDma() override {}

    // Stable copies for the editor renderer and unit tests.
    std::vector<uint32_t> copyDisplayList() const;
    std::vector<uint8_t> copyRamG(uint32_t address, uint32_t size) const;
    uint64_t frameSerial() const noexcept;

private:
    struct FontInfo { uint32_t header = 0; uint8_t firstChar = 0; bool configured = false; };
    std::array<FontInfo, 32> fonts_{};

    void executeCommandStream();
    void appendDisplayListWord(uint32_t word);

    mutable std::mutex mutex_;
    std::vector<uint8_t> ramG_;
    std::vector<uint32_t> commandWords_;
    std::vector<uint32_t> displayList_;
    uint32_t commandOffset_ = 0;
    uint32_t displayListOffset_ = 0;
    uint64_t frameSerial_ = 0;
    int brightness_ = 255;
    int rotation_ = 0;
    bool powered_ = true;
    bool commandListOpen_ = false;
};
