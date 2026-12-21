#pragma once

#include "ConfigManager.h"
#include "Platform.h"
#include "DesktopFileSystem.h"
#include "DesktopDisplayDriver.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>

class DesktopTimer final : public Timer
{
public:
    DesktopTimer();
    uint32_t millis() override;
    uint32_t micros() override;
    void delay(int ms) override;
    uint32_t clockCycles() override;
    uint32_t clockCyclesPerUs() override;
private:
    std::chrono::steady_clock::time_point start_;
};

class DesktopCodec final : public Sgtl5000
{
public:
    void init() override {}
    void setInputType(InputType) override {}
    void setHeadphoneSource(HeadphoneSource) override {}
    void setLineInLevel(int) override {}
    void setMicGain(int) override {}
    void setHeadphoneMuted(bool) override {}
    void setMasterVolume(float) override {}
    void setAutoVolumeEnabled(bool) override {}
    void configureAutoVolume(AutoVolumeParams*) override {}
    void setEnhanceBassEnabled(bool) override {}
    void configureEnhanceBass(EnhanceBassParams*) override {}
    void setEqualizerType(EqualizerType) override {}
    void configureFiveBandEqualizer(float*) override {}
    void enableSurroundSound(bool) override {}
    void configureSurroundSound(SurroundSoundParams*) override {}
    void enableHardwareProcessor(bool) override {}
};

class DesktopRadio final : public Radio
{
public:
    void enableLineInput(bool) override {}
    void enable(bool) override {}
    bool setFrequency(float) override { return false; }
    void setSeekCallback(void (*)(void)) override {}
    void seek(SeekDirection) override {}
    void updateSeek() override {}
    bool updateRDS() override { return false; }
    float getFrequency() override { return 0.0f; }
    float getBaseFrequency() override { return 0.0f; }
    float getSpacing() override { return 0.0f; }
    bool isinitialized() override { return false; }
    void clearRDS() override {}
    void setRegion(Region) override {}
    bool isRegionChanged() override { return false; }
    char* getStationName() override { return stationName_; }
private:
    char stationName_[1] = {0};
};

class DesktopUsb final : public Usb
{
public:
    void init() override {}
    void reset() override {}
    void update() override {}
    void setClassState(ClassType, bool) override {}
    bool getClassState(ClassType) override { return false; }
    bool isAttached() override { return false; }
};

class DesktopConfigManager final : public ConfigManager
{
public:
    bool readData(int address, void* data, int size) override;
    void writeData(int address, void* data, int size) override;
private:
    std::array<uint8_t, 4096> data_{};
};

class DesktopCrcCalculator final : public CrcCalculator
{
public:
    uint32_t calculate32bitCrc(const uint8_t* data, uint16_t length) override;
};

// Supplies the non-null platform services required by TrackerImpl::initDesktop.
// Physical controls, display, USB audio and hardware MIDI remain host/UI responsibilities.
class DesktopPlatform final : public Platform
{
public:
    explicit DesktopPlatform(const std::filesystem::path& sampleRoot);

    void setPowerMode(bool) override {}
    void resetMCU() override {}
    void runBootloader(char*) override {}
    void setPowerButtonCallback(PowerButtonCallback) override {}
    bool getPowerButtonState() override { return false; }
    bool readForceStartUp() override { return false; }

    Sgtl5000* getCodecAudio() override { return &codec_; }
    Radio* getRadio() override { return &radio_; }
    SwitchGroup* getButtons() override { return nullptr; }
    SwitchGroup* getPads() override { return nullptr; }
    Leds* getLeds() override { return nullptr; }
    Battery* getBattery() override { return nullptr; }
    Timer* getTimer() override { return &timer_; }
    Encoder* getEncoder() override { return nullptr; }
    DisplayDriver* getDisplayDriver() override { return &displayDriver_; }
    UsbAudio* getUsbAudio() override { return nullptr; }
    UartMidi* getUartMidi() override { return nullptr; }
    UsbMidi* getUsbMidi() override { return nullptr; }
    ConfigManager* getConfigManager() override { return &config_; }
    FileSystem* getFileSystem() override { return &fileSystem_; }
    CrcCalculator* getCrcCalculator() override { return &crc_; }
    SystemInfo* getSystemInfo() override { return &systemInfo_; }
    Usb* getUsb() override { return &usb_; }

    DesktopFileSystem& fileSystem() { return fileSystem_; }
    DesktopDisplayDriver& displayDriver() { return displayDriver_; }

private:
    DesktopTimer timer_;
    DesktopDisplayDriver displayDriver_;
    DesktopCodec codec_;
    DesktopRadio radio_;
    DesktopUsb usb_;
    DesktopConfigManager config_;
    DesktopCrcCalculator crc_;
    DesktopFileSystem fileSystem_;
    SystemInfo systemInfo_{"DRAMA1-DESKTOP"};
};
