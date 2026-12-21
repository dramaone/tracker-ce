#include "DesktopDisplayDriver.h"

#include <algorithm>
#include <cstring>
#include <string>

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
    // Emulate the FT81x font/text coprocessor commands by expanding text into
    // native BITMAPS primitives. The original firmware still supplies the
    // compressed fonts, glyph metrics and bitmap data in RAM_G.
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
            else if (source == kRamDlAddress && destination < ramG_.size())
            {
                // The firmware stages multi-part controls in RAM_DL, then
                // copies each stage into its reserved RAM_G slot before the
                // final display list appends those saved fragments.
                const size_t available = displayList_.size() * sizeof(uint32_t);
                const size_t count = std::min<size_t>(
                    bytes, std::min(ramG_.size() - destination, available));
                if (count != 0)
                    std::memcpy(ramG_.data() + destination, displayList_.data(), count);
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
            const uint32_t handle = readWord(commandWords_, i + 1u);
            if (handle < fonts_.size())
            {
                fonts_[handle].header = readWord(commandWords_, i + 2u);
                fonts_[handle].firstChar = static_cast<uint8_t>(readWord(commandWords_, i + 3u));
                fonts_[handle].configured = true;
            }
            i = std::min(commandWords_.size(), i + 4u);
            continue;
        }
        if (word == kCmdText)
        {
            const int x = static_cast<int16_t>(readWord(commandWords_, i + 1u) & 0xffffu);
            const int y = static_cast<int16_t>(readWord(commandWords_, i + 2u) & 0xffffu);
            const uint32_t handle = readWord(commandWords_, i + 3u);
            const uint32_t options = readWord(commandWords_, i + 4u);
            (void)options; // Alignment/formatting flags are handled in a later pass.
            i = std::min(commandWords_.size(), i + 5u);
            std::string text;
            bool terminated = false;
            while (i < commandWords_.size() && !terminated)
            {
                const uint32_t packed = commandWords_[i++];
                for (unsigned byte = 0; byte < 4u; ++byte)
                {
                    const char ch = static_cast<char>((packed >> (byte * 8u)) & 0xffu);
                    if (ch == 0) { terminated = true; break; }
                    text.push_back(ch);
                }
            }

            // CMD_TEXT uses the currently selected bitmap handle. FT81x SETFONT2
            // points at a 148-byte font header: the first 128 bytes are glyph
            // advances, followed by the bitmap format/layout metadata.
            if (handle > 0 && handle < fonts_.size() && fonts_[handle].configured)
            {
                const auto& font = fonts_[handle];
                int penX = x;
                uint32_t cell = 0;
                const uint32_t header = font.header;
                // SETFONT2's bitmap configuration is persistent in the FT81x
                // coprocessor. Re-emit it into each desktop display list so the
                // software rasteriser sees the same glyph atlas state.
                if (header + 140u < ramG_.size())
                {
                    const uint32_t format = ramG_[header + 128u];
                    const uint32_t stride = ramG_[header + 132u];
                    const uint32_t glyphWidth = ramG_[header + 136u];
                    const uint32_t glyphHeight = ramG_[header + 140u];
                    appendDisplayListWord(0x05000000u | handle);
                    appendDisplayListWord(0x01000000u | (header + 148u));
                    appendDisplayListWord(0x07000000u | ((format & 31u) << 19u) |
                                          ((stride & 1023u) << 9u) | (glyphHeight & 511u));
                    appendDisplayListWord(0x08000000u | ((glyphWidth & 511u) << 9u) |
                                          (glyphHeight & 511u));
                }
                for (unsigned ch = 0; ch < 128u && ch < font.firstChar; ++ch)
                    if (header + ch < ramG_.size() && ramG_[header + ch] != 0) ++cell;

                for (unsigned char ch : text)
                {
                    if (ch >= 128u) continue;
                    const uint8_t advance = header + ch < ramG_.size() ? ramG_[header + ch] : 0;
                    if (ch >= font.firstChar && advance != 0)
                    {
                        appendDisplayListWord(0x05000000u | handle); // BITMAP_HANDLE
                        appendDisplayListWord(0x06000000u | (cell & 0x7fu)); // CELL
                        appendDisplayListWord(0x1f000001u); // BEGIN(BITMAPS)
                        const uint32_t vx = static_cast<uint32_t>(std::clamp(penX, 0, 511));
                        const uint32_t vy = static_cast<uint32_t>(std::clamp(y, 0, 511));
                        appendDisplayListWord(0x80000000u | (vx << 21u) | (vy << 12u) |
                                              (handle << 7u) | (cell & 0x7fu));
                        appendDisplayListWord(0x21000000u); // END
                    }
                    if (ch >= font.firstChar && advance != 0) ++cell;
                    penX += advance;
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
