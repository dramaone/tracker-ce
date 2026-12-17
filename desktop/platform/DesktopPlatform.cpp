#include "DesktopPlatform.h"

#include <algorithm>
#include <cstring>
#include <thread>

DesktopTimer::DesktopTimer() : start_(std::chrono::steady_clock::now()) {}
uint32_t DesktopTimer::millis()
{
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - start_).count());
}
uint32_t DesktopTimer::micros()
{
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - start_).count());
}
void DesktopTimer::delay(int ms) { if (ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
uint32_t DesktopTimer::clockCycles() { return micros() * clockCyclesPerUs(); }
uint32_t DesktopTimer::clockCyclesPerUs() { return 1000; }

bool DesktopConfigManager::readData(int address, void* data, int size)
{
    if (!data || address < 0 || size < 0 ||
        static_cast<size_t>(address) + static_cast<size_t>(size) > data_.size()) return false;
    std::memcpy(data, data_.data() + address, static_cast<size_t>(size));
    return true;
}
void DesktopConfigManager::writeData(int address, void* data, int size)
{
    if (!data || address < 0 || size < 0 ||
        static_cast<size_t>(address) + static_cast<size_t>(size) > data_.size()) return;
    std::memcpy(data_.data() + address, data, static_cast<size_t>(size));
}

uint32_t DesktopCrcCalculator::calculate32bitCrc(const uint8_t* data, uint16_t length)
{
    uint32_t crc = 0xffffffffU;
    if (!data && length != 0) return 0;
    for (uint16_t i = 0; i < length; ++i)
    {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
    }
    return ~crc;
}

DesktopPlatform::DesktopPlatform(const std::filesystem::path& sampleRoot)
    : fileSystem_(sampleRoot)
{
}
