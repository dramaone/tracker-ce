#pragma once

#include <stdint.h>

// Bounded metadata view of the MMD1 format used by OctaMED Professional.
// All offsets are relative to the beginning of the supplied module buffer.
// No allocation is performed; the caller retains ownership of the source data.
struct OctaMedMmd1Module
{
    static constexpr uint16_t kMaxBlocks = 64;
    static constexpr uint16_t kMaxOrders = 256;
    static constexpr uint8_t kMaxSamples = 63;
    static constexpr uint16_t kMaxRows = 3200;
    static constexpr uint8_t kMaxTracks = 16;

    struct Block
    {
        uint32_t offset;
        uint32_t blockInfoOffset;
        uint16_t tracks;
        uint16_t rows;
    };

    uint32_t moduleLength;
    uint32_t songOffset;
    uint32_t blockArrayOffset;
    uint32_t sampleArrayOffset;
    uint32_t expansionOffset;
    uint32_t instrumentInfoOffset;
    uint16_t instrumentInfoEntrySize;
    uint16_t instrumentInfoCount;
    uint16_t blockCount;
    uint16_t orderLength;
    uint16_t defaultTempo;
    uint8_t flags;
    uint8_t flags2;
    uint8_t tempo2;
    uint8_t sampleCount;
    uint8_t embeddedInstrumentCount;
    uint8_t trackCount;
    uint8_t orders[kMaxOrders];
    Block blocks[kMaxBlocks];
};

struct OctaMedMmd1Cell
{
    uint8_t note;       // 0 = empty, 1 = C-1, 2 = C#1, ...
    uint8_t instrument; // 0-based MMD instrument index
    uint8_t command;
    uint8_t parameter;
};

// Parse and validate an MMD1 module's first song, block table and order list.
// The module may have a zero modlen field (as found in some OctaMED Pro files);
// in that case the supplied buffer length is the validation boundary.
bool parseOctamedMmd1(const uint8_t* data,
                      uint32_t dataLength,
                      OctaMedMmd1Module& destination);

// Read one four-byte MMD1 cell after a successful parse.
bool readOctamedMmd1Cell(const uint8_t* data,
                         uint32_t dataLength,
                         const OctaMedMmd1Module& module,
                         uint16_t blockIndex,
                         uint16_t row,
                         uint16_t track,
                         OctaMedMmd1Cell& destination);

struct OctaMedMmd1OrderSegment
{
    uint8_t blockIndex;
    uint16_t firstRow;
    uint16_t rowCount;
};

// Expand the MMD1 order into Tracker-sized chunks. Blocks longer than 128
// rows become consecutive segments; the caller supplies the bounded output.
bool expandOctamedMmd1Order(const OctaMedMmd1Module& module,
                            OctaMedMmd1OrderSegment* destination,
                            uint16_t destinationCapacity,
                            uint16_t& destinationCount);

 // Copy a null-terminated instrument label into caller-owned storage.
 // Returns false when the module has no name for this instrument slot.
bool readOctamedMmd1InstrumentName(const uint8_t* data,
                                   uint32_t dataLength,
                                   const OctaMedMmd1Module& module,
                                   uint8_t instrumentIndex,
                                   char* destination,
                                   uint8_t destinationCapacity);


// Lossless four-channel row window for the native OctaMED import pipeline.
// MED note/command bytes are deliberately retained verbatim here; conversion
// to Tracker note numbers and native FX is a separate, verified step.
struct OctaMedMmd1PatternData
{
    static constexpr uint8_t kChannels = 4;
    static constexpr uint16_t kRows = 128;
    uint16_t rowCount;
    OctaMedMmd1Cell cell[kChannels][kRows];
};

// Read one expanded order segment into a fixed-size raw pattern window.
// Rejects non-four-track blocks rather than silently dropping channels.
bool readOctamedMmd1PatternSegment(const uint8_t* data,
                                   uint32_t dataLength,
                                   const OctaMedMmd1Module& module,
                                   const OctaMedMmd1OrderSegment& segment,
                                   OctaMedMmd1PatternData& destination);
