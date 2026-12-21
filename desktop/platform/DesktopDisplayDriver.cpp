#include "DesktopDisplayDriver.h"

#include <algorithm>
#include <cstring>

namespace
{
constexpr uint32_t kCmdDlStart = 0xffffff00u;
constexpr uint32_t kCmdSwap = 0xffffff01u;
constexpr uint32_t kCmdGetProps = 0xffffff45u;
constexpr uint32_t kCmdMemCpy = 0xffffff1du;
constexpr uint32_t kCmdAppend = 0xffffff3eu;
constexpr uint32_t kCmdSetFont2 = 0xffffff9bu;
constexpr uint32_t kCmdText = 0xffffff2cu;
constexpr uint32_t kCmdGradient = 0xffffff0bu;
constexpr uint32_t kRamDlAddress = 0x300000u;

uint32_t readWord(const std::vector<uint32_t>& words, size_t index)
{
    return index < words.size() ? words[index] : 0u;
}
}

DesktopDisplayDriver::DesktopDisplayDriver()
    : ramG_(kRamGSize, 0)
{
    commandWords_.reserve(4096);
    displayList_.reserve(8192);
}

void DesktopDisplayDriver::setPowerState(bool state)
{
    std::lock_guard<std::mutex> lock(mutex_);
    powered_ = state;
}

void DesktopDisplayDriver::setBrightness(int value)
{
    std::lock_guard<std::mutex> lock(mutex_);
    brightness_ = std::clamp(value, 0, 255);
}

void DesktopDisplayDriver::setRotation(int value)
{
    std::lock_guard<std::mutex> lock(mutex_);
    rotation_ = value;
}

void DesktopDisplayDriver::getImgProps(uint32_t& addr, uint32_t& width, uint32_t& height)
{
    std::lock_guard<std::mutex> lock(mutex_);
    addr = 0;
    width = 0;
    height = 0;
}

uint32_t DesktopDisplayDriver::getDisplayListOffset()
{
    std::lock_guard<std::mutex> lock(mutex_);
    return displayListOffset_;
}

void DesktopDisplayDriver::IncCMDOffset(uint16_t value)
{
    std::lock_guard<std::mutex> lock(mutex_);
    commandOffset_ += value;
}

void DesktopDisplayDriver::WriteData32(uint32_t data)
{
    std::lock_guard<std::mutex> lock(mutex_);
    commandWords_.push_back(data);
}

void DesktopDisplayDriver::beginCoProList()
{
    beginCoProListNoCheck();
}

void DesktopDisplayDriver::beginCoProListNoCheck()
{
    std::lock_guard<std::mutex> lock(mutex_);
    commandWords_.clear();
    commandOffset_ = 0;
    commandListOpen_ = true;
}

void DesktopDisplayDriver::endCoProList()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!commandListOpen_)
        return;
    executeCommandStream();
    commandListOpen_ = false;
}

void DesktopDisplayDriver::awaitCoProEmpty() {}

uint8_t DesktopDisplayDriver::isCoProEmpty()
{
    std::lock_guard<std::mutex> lock(mutex_);
    return commandListOpen_ ? 0u : 1u;
}

void DesktopDisplayDriver::writeDataRAMG(const uint8_t* data, uint32_t size, uint32_t address)
{
    if (!data || address >= ramG_.size())
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    const auto count = std::min<size_t>(size, ramG_.size() - address);
    std::memcpy(ramG_.data() + address, data, count);
}

void DesktopDisplayDriver::writeFontRAMG(const uint8_t* data, uint32_t size, uint32_t address)
{
    writeDataRAMG(data, size, address);
}

void DesktopDisplayDriver::readDataRAMG(uint8_t* data, uint32_t size, uint32_t address)
{
    if (!data)
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (address >= ramG_.size())
    {
        std::memset(data, 0, size);
        return;
    }
    const auto count = std::min<size_t>(size, ramG_.size() - address);
    std::memcpy(data, ramG_.data() + address, count);
    if (count < size)
        std::memset(data + count, 0, size - count);
}

void DesktopDisplayDriver::readBackDataRAMG(uint8_t* data, uint32_t size, uint32_t address)
{
    readDataRAMG(data, size, address);
}

uint8_t DesktopDisplayDriver::sendString(const char* string, uint32_t length)
{
    if (!string)
        return 0;
    std::lock_guard<std::mutex> lock(mutex_);
    const size_t textLength = length == 0 ? std::strlen(string) : length;
    const size_t paddedLength = (textLength + 1u + 3u) & ~size_t(3u);
    const auto* bytes = reinterpret_cast<const uint8_t*>(string);
    for (size_t offset = 0; offset < paddedLength; offset += 4u)
    {
        uint32_t word = 0;
        for (size_t byte = 0; byte < 4u; ++byte)
        {
            const size_t index = offset + byte;
            if (index < textLength)
                word |= static_cast<uint32_t>(bytes[index]) << (byte * 8u);
        }
        commandWords_.push_back(word);
    }
    return static_cast<uint8_t>(paddedLength);
}

void DesktopDisplayDriver::writeDataToCMD(const uint8_t* data, uint32_t size)
{
    if (!data || size == 0)
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    const size_t words = (size + 3u) / 4u;
    const auto* source = reinterpret_cast<const uint8_t*>(data);
    for (size_t i = 0; i < words; ++i)
    {
        uint32_t word = 0;
        const size_t offset = i * 4u;
        std::memcpy(&word, source + offset, std::min<size_t>(4u, size - offset));
        commandWords_.push_back(word);
    }
}

void DesktopDisplayDriver::appendDisplayListWord(uint32_t word)
{
    displayList_.push_back(word);
    displayListOffset_ = static_cast<uint32_t>(displayList_.size() * sizeof(uint32_t));
}

void DesktopDisplayDriver::executeCommandStream()
{
    // FT81x coprocessor commands are interleaved with display-list words.
    // This first transport layer records native display-list words and handles
    // memory/list commands. Widget/font commands are retained for the renderer
    // layer rather than guessed at here.
    size_t i = 0;
    while (i < commandWords_.size())
    {
        const uint32_t word = readWord(commandWords_, i);
        if (word == kCmdDlStart)
        {
            displayList_.clear();
            displayListOffset_ = 0;
            ++i;
            continue;
        }
        if (word == kCmdSwap)
        {
            ++frameSerial_;
            ++i;
            continue;
        }
        if (word == kCmdGetProps)
        {
            i = std::min(commandWords_.size(), i + 4u);
            continue;
        }
        if (word == kCmdMemCpy)
        {
            const uint32_t destination = readWord(commandWords_, i + 1u);
            const uint32_t source = readWord(commandWords_, i + 2u);
            const uint32_t bytes = readWord(commandWords_, i + 3u);
            if (destination < ramG_.size() && source < ramG_.size())
            {
                const auto count = std::min<size_t>(
                    bytes, std::min(ramG_.size() - destination, ramG_.size() - source));
                std::memmove(ramG_.data() + destination, ramG_.data() + source, count);
            }
            else if (destination == kRamDlAddress && source == kRamDlAddress)
            {
                // A no-op self-copy is used by the firmware's display-list cache.
            }
            i = std::min(commandWords_.size(), i + 4u);
            continue;
        }
        if (word == kCmdAppend)
        {
            const uint32_t address = readWord(commandWords_, i + 1u);
            const uint32_t bytes = readWord(commandWords_, i + 2u);
            if (address < ramG_.size())
            {
                const auto count = std::min<size_t>(bytes, ramG_.size() - address);
                for (size_t offset = 0; offset + 3u < count; offset += 4u)
                {
                    uint32_t dlWord = 0;
                    std::memcpy(&dlWord, ramG_.data() + address + offset, 4u);
                    appendDisplayListWord(dlWord);
                }
            }
            i = std::min(commandWords_.size(), i + 3u);
            continue;
        }
        if (word == kCmdSetFont2)
        {
            i = std::min(commandWords_.size(), i + 4u);
            continue;
        }
        if (word == kCmdText)
        {
            i = std::min(commandWords_.size(), i + 3u);
            bool terminated = false;
            while (i < commandWords_.size() && !terminated)
            {
                const uint32_t packed = commandWords_[i++];
                for (unsigned byte = 0; byte < 4u; ++byte)
                {
                    if (((packed >> (byte * 8u)) & 0xffu) == 0u)
                    {
                        terminated = true;
                        break;
                    }
                }
            }
            continue;
        }
        if (word == kCmdGradient)
        {
            i = std::min(commandWords_.size(), i + 6u);
            continue;
        }

        // FT81x vertices are encoded by their top two bits, not by the
        // top-byte opcode used by the other display-list instructions.
        // Preserve both VERTEX2F (01) and VERTEX2II (10), otherwise the
        // renderer never receives the geometry that positions the primitives.
        const uint32_t vertexTag = word & 0xc0000000u;
        const bool isVertex = vertexTag == 0x40000000u || vertexTag == 0x80000000u;
        if (isVertex || (word >> 24u) <= 45u)
            appendDisplayListWord(word);
        ++i;
    }
}

std::vector<uint32_t> DesktopDisplayDriver::copyDisplayList() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return displayList_;
}

std::vector<uint8_t> DesktopDisplayDriver::copyRamG(uint32_t address, uint32_t size) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (address >= ramG_.size())
        return {};
    const auto count = std::min<size_t>(size, ramG_.size() - address);
    return { ramG_.begin() + address, ramG_.begin() + address + count };
}

uint64_t DesktopDisplayDriver::frameSerial() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);
    return frameSerial_;
}
