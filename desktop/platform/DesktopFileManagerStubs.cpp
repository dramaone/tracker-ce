#include "fileManager.h"

// The desktop plugin delegates audio export to the DAW. The firmware's
// removable-media sample-export progress counter is not part of this build.
uint32_t cFileManager::getTotalSamplesMemoryExported()
{
    return 0;
}
