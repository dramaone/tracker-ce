#include "OctaMedMmd1Importer.h"

#include <string.h>

namespace
{
static constexpr uint32_t kMmdHeaderSize = 52;
static constexpr uint32_t kMmdSampleDescriptorSize = 8;
static constexpr uint32_t kMmdSongHeaderSize = 284;
static constexpr uint32_t kMmdBlockHeaderSize = 8;
static constexpr uint32_t kMmdBlockInfoSize = 36;
static constexpr uint32_t kMmdExpansionHeaderSize = 28;
static constexpr uint32_t kMmdInstrumentNameSize = 40;
static constexpr uint32_t kMmdCellSize = 4;

bool rangeIsValid(uint32_t offset, uint32_t length, uint32_t limit)
{
    return offset <= limit && length <= limit - offset;
}

uint16_t readBE16(const uint8_t* data)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8) |
                                 static_cast<uint16_t>(data[1]));
}

uint32_t readBE32(const uint8_t* data)
{
    return (static_cast<uint32_t>(data[0]) << 24) |
           (static_cast<uint32_t>(data[1]) << 16) |
           (static_cast<uint32_t>(data[2]) << 8) |
           static_cast<uint32_t>(data[3]);
}
} // namespace

bool parseOctamedMmd1(const uint8_t* data,
                      uint32_t dataLength,
                      OctaMedMmd1Module& destination)
{
    memset(&destination, 0, sizeof(destination));

    if (data == nullptr || !rangeIsValid(0, kMmdHeaderSize, dataLength))
        return false;

    if (data[0] != 'M' || data[1] != 'M' || data[2] != 'D' || data[3] != '1')
        return false;

    const uint32_t declaredLength = readBE32(data + 4);
    const uint32_t limit = declaredLength == 0 ? dataLength : declaredLength;

    if (limit > dataLength || !rangeIsValid(0, kMmdHeaderSize, limit))
        return false;

    const uint32_t songOffset = readBE32(data + 8);
    const uint32_t blockArrayOffset = readBE32(data + 16);
    const uint32_t sampleArrayOffset = readBE32(data + 24);
    const uint32_t expansionOffset = readBE32(data + 32);

    // MMD0/MMD1 keep 63 eight-byte instrument descriptors immediately
    // before the common 284-byte song header.
    if (songOffset > UINT32_MAX -
                         (OctaMedMmd1Module::kMaxSamples * kMmdSampleDescriptorSize))
        return false;

    const uint32_t songHeaderOffset =
      songOffset + (OctaMedMmd1Module::kMaxSamples * kMmdSampleDescriptorSize);

    if (songOffset < kMmdHeaderSize ||
        !rangeIsValid(songOffset,
                      (OctaMedMmd1Module::kMaxSamples * kMmdSampleDescriptorSize) +
                        kMmdSongHeaderSize,
                      limit) ||
        !rangeIsValid(blockArrayOffset, 4, limit))
        return false;

    const uint8_t* song = data + songHeaderOffset;
    const uint16_t blockCount = readBE16(song);
    const uint16_t orderLength = readBE16(song + 2);
    const uint16_t defaultTempo = readBE16(song + 260);
    const uint8_t sampleCount = song[283];

    if (blockCount == 0 || blockCount > OctaMedMmd1Module::kMaxBlocks ||
        orderLength == 0 || orderLength > OctaMedMmd1Module::kMaxOrders ||
        sampleCount > OctaMedMmd1Module::kMaxSamples ||
        !rangeIsValid(blockArrayOffset, static_cast<uint32_t>(blockCount) * 4, limit))
        return false;

    if (sampleCount > 0 && sampleArrayOffset != 0 &&
        !rangeIsValid(sampleArrayOffset, static_cast<uint32_t>(sampleCount) * 4, limit))
        return false;

    uint32_t instrumentInfoOffset = 0;
    uint16_t instrumentInfoCount = 0;
    uint16_t instrumentInfoEntrySize = 0;
    if (expansionOffset != 0)
    {
        if (!rangeIsValid(expansionOffset, kMmdExpansionHeaderSize, limit))
            return false;

        instrumentInfoOffset = readBE32(data + expansionOffset + 20);
        instrumentInfoCount = readBE16(data + expansionOffset + 24);
        instrumentInfoEntrySize = readBE16(data + expansionOffset + 26);

        if (instrumentInfoCount > OctaMedMmd1Module::kMaxSamples)
            return false;

        if (instrumentInfoOffset != 0)
        {
            if (instrumentInfoEntrySize < kMmdInstrumentNameSize ||
                !rangeIsValid(instrumentInfoOffset,
                              static_cast<uint32_t>(instrumentInfoCount) *
                                instrumentInfoEntrySize,
                              limit))
                return false;
        }
        else if (instrumentInfoCount != 0)
        {
            return false;
        }
    }

    destination.moduleLength = limit;
    destination.songOffset = songOffset;
    destination.blockArrayOffset = blockArrayOffset;
    destination.sampleArrayOffset = sampleArrayOffset;
    destination.expansionOffset = expansionOffset;
    destination.instrumentInfoOffset = instrumentInfoOffset;
    destination.instrumentInfoCount = instrumentInfoCount;
    destination.instrumentInfoEntrySize = instrumentInfoEntrySize;
    destination.blockCount = blockCount;
    destination.orderLength = orderLength;
    destination.defaultTempo = defaultTempo;
    destination.flags = song[263];
    destination.flags2 = song[264];
    destination.tempo2 = song[265];
    destination.sampleCount = sampleCount;

    for (uint16_t order = 0; order < orderLength; ++order)
    {
        const uint8_t pattern = song[4 + order];
        if (pattern >= blockCount)
            return false;
        destination.orders[order] = pattern;
    }

    uint8_t widestBlock = 0;
    for (uint16_t blockIndex = 0; blockIndex < blockCount; ++blockIndex)
    {
        const uint32_t blockOffset =
          readBE32(data + blockArrayOffset + (static_cast<uint32_t>(blockIndex) * 4));

        if (!rangeIsValid(blockOffset, kMmdBlockHeaderSize, limit))
            return false;

        const uint8_t* block = data + blockOffset;
        const uint16_t tracks = readBE16(block);
        const uint16_t rows = static_cast<uint16_t>(readBE16(block + 2) + 1);
        const uint32_t blockInfoOffset = readBE32(block + 4);

        // MMD1 (OctaMED Pro) uses 4/8/12/16 tracks and stores the
        // final row index, so a stored value of 255 means 256 rows.
        if ((tracks != 4 && tracks != 8 && tracks != 12 && tracks != 16) ||
            rows == 0 || rows > OctaMedMmd1Module::kMaxRows)
            return false;

        const uint32_t cellBytes =
          static_cast<uint32_t>(tracks) * static_cast<uint32_t>(rows) * kMmdCellSize;

        if (!rangeIsValid(blockOffset + kMmdBlockHeaderSize, cellBytes, limit))
            return false;

        if (blockInfoOffset != 0 && !rangeIsValid(blockInfoOffset, kMmdBlockInfoSize, limit))
            return false;

        destination.blocks[blockIndex].offset = blockOffset;
        destination.blocks[blockIndex].blockInfoOffset = blockInfoOffset;
        destination.blocks[blockIndex].tracks = tracks;
        destination.blocks[blockIndex].rows = rows;

        if (tracks > widestBlock)
            widestBlock = static_cast<uint8_t>(tracks);
    }

    // Instrument payload pointers are optional in OctaMED Pro MMD1 files.
    // When present, validate each pointer and its six-byte instrument header.
    uint8_t embeddedInstrumentCount = 0;
    if (sampleCount > 0 && sampleArrayOffset != 0)
    {
        for (uint8_t sample = 0; sample < sampleCount; ++sample)
        {
            const uint32_t instrumentOffset =
              readBE32(data + sampleArrayOffset + (static_cast<uint32_t>(sample) * 4));
            if (instrumentOffset != 0)
            {
                if (!rangeIsValid(instrumentOffset, 6, limit))
                    return false;

                const uint32_t payloadLength = readBE32(data + instrumentOffset);
                if (!rangeIsValid(instrumentOffset + 6, payloadLength, limit))
                    return false;

                ++embeddedInstrumentCount;
            }
        }
    }

    destination.embeddedInstrumentCount = embeddedInstrumentCount;
    destination.trackCount = widestBlock;
    return true;
}

bool readOctamedMmd1Cell(const uint8_t* data,
                         uint32_t dataLength,
                         const OctaMedMmd1Module& module,
                         uint16_t blockIndex,
                         uint16_t row,
                         uint16_t track,
                         OctaMedMmd1Cell& destination)
{
    if (data == nullptr || module.moduleLength > dataLength ||
        blockIndex >= module.blockCount)
        return false;

    const OctaMedMmd1Module::Block& block = module.blocks[blockIndex];
    if (row >= block.rows || track >= block.tracks)
        return false;

    const uint32_t cellIndex =
      (static_cast<uint32_t>(row) * block.tracks) + track;
    const uint32_t cellOffset =
      block.offset + kMmdBlockHeaderSize + (cellIndex * kMmdCellSize);

    if (!rangeIsValid(cellOffset, kMmdCellSize, module.moduleLength))
        return false;

    const uint8_t* cell = data + cellOffset;
    destination.note = static_cast<uint8_t>(cell[0] & 0x7F);
    destination.instrument = static_cast<uint8_t>(cell[1] & 0x3F);
    destination.command = cell[2];
    destination.parameter = cell[3];
    return true;
}


bool expandOctamedMmd1Order(const OctaMedMmd1Module& module,
                            OctaMedMmd1OrderSegment* destination,
                            uint16_t destinationCapacity,
                            uint16_t& destinationCount)
{
    destinationCount = 0;

    if (destination == nullptr || module.blockCount == 0 ||
        module.blockCount > OctaMedMmd1Module::kMaxBlocks ||
        module.orderLength == 0 ||
        module.orderLength > OctaMedMmd1Module::kMaxOrders)
        return false;

    for (uint16_t order = 0; order < module.orderLength; ++order)
    {
        const uint8_t blockIndex = module.orders[order];
        if (blockIndex >= module.blockCount)
            return false;

        const uint16_t blockRows = module.blocks[blockIndex].rows;
        if (blockRows == 0 || blockRows > OctaMedMmd1Module::kMaxRows)
            return false;

        for (uint16_t firstRow = 0; firstRow < blockRows; firstRow += 128)
        {
            if (destinationCount >= destinationCapacity)
            {
                destinationCount = 0;
                return false;
            }

            const uint16_t remainingRows = static_cast<uint16_t>(blockRows - firstRow);
            const uint16_t segmentRows = remainingRows > 128 ? 128 : remainingRows;

            destination[destinationCount].blockIndex = blockIndex;
            destination[destinationCount].firstRow = firstRow;
            destination[destinationCount].rowCount = segmentRows;
            ++destinationCount;
        }
    }

    return true;
}


bool readOctamedMmd1InstrumentName(const uint8_t* data,
                                   uint32_t dataLength,
                                   const OctaMedMmd1Module& module,
                                   uint8_t instrumentIndex,
                                   char* destination,
                                   uint8_t destinationCapacity)
{
    if (destination == nullptr || destinationCapacity == 0)
        return false;

    destination[0] = '\0';
    if (data == nullptr || module.moduleLength > dataLength ||
        module.instrumentInfoOffset == 0 ||
        instrumentIndex >= module.instrumentInfoCount ||
        module.instrumentInfoEntrySize < kMmdInstrumentNameSize)
        return false;

    const uint32_t nameOffset =
      module.instrumentInfoOffset +
      (static_cast<uint32_t>(instrumentIndex) * module.instrumentInfoEntrySize);

    if (!rangeIsValid(nameOffset, kMmdInstrumentNameSize, module.moduleLength))
        return false;

    const uint8_t* name = data + nameOffset;
    uint8_t length = 0;
    while (length < kMmdInstrumentNameSize && name[length] != 0)
        ++length;

    const uint8_t copyLength =
      length < destinationCapacity - 1 ? length : destinationCapacity - 1;
    memcpy(destination, name, copyLength);
    destination[copyLength] = '\0';
    return true;
}


bool readOctamedMmd1PatternSegment(const uint8_t* data,
                                   uint32_t dataLength,
                                   const OctaMedMmd1Module& module,
                                   const OctaMedMmd1OrderSegment& segment,
                                   OctaMedMmd1PatternData& destination)
{
    memset(&destination, 0, sizeof(destination));

    if (data == nullptr || module.moduleLength > dataLength ||
        segment.blockIndex >= module.blockCount ||
        segment.rowCount == 0 || segment.rowCount > OctaMedMmd1PatternData::kRows)
        return false;

    const OctaMedMmd1Module::Block& block = module.blocks[segment.blockIndex];
    if (block.tracks != OctaMedMmd1PatternData::kChannels ||
        segment.firstRow >= block.rows ||
        segment.rowCount > block.rows - segment.firstRow)
        return false;

    for (uint16_t row = 0; row < segment.rowCount; ++row)
    {
        for (uint8_t channel = 0; channel < OctaMedMmd1PatternData::kChannels; ++channel)
        {
            if (!readOctamedMmd1Cell(data, dataLength, module,
                                     segment.blockIndex,
                                     static_cast<uint16_t>(segment.firstRow + row),
                                     channel,
                                     destination.cell[channel][row]))
            {
                memset(&destination, 0, sizeof(destination));
                return false;
            }
        }
    }

    destination.rowCount = segment.rowCount;
    return true;
}
