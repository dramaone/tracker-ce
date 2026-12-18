#pragma once

#include "mtStructs.h"

#include <cstdint>

class DesktopPatternEditorState
{
  public:
    void setPreviousUsedFx(uint8_t value) { previousUsedFx = value; }
    uint8_t getPreviousUsedFx() const { return previousUsedFx; }
    void setPreviousUsedFxValue(uint8_t value) { previousUsedFxValue = value; }
    uint8_t getPreviousUsedFxValue() const { return previousUsedFxValue; }

  private:
    uint8_t previousUsedFx = 0;
    uint8_t previousUsedFxValue = 0;
};

class DesktopInterfaceGlobals
{
  public:
    uint8_t fxIdToName(uint8_t id) const;
    int16_t fxNameToId(int16_t name) const;
};

extern DesktopPatternEditorState patternEditor;
extern DesktopInterfaceGlobals interfaceGlobals;

uint8_t isMultiSelection();
