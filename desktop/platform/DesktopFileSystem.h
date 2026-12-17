#pragma once

#include "Platform.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// Host filesystem adapter for the original firmware FileSystem contract.
// Fast sector mapping is intentionally unsupported: VoiceStreamManager then
// selects its existing synchronous file-read fallback.
class DesktopFileSystem final : public FileSystem
{
public:
    explicit DesktopFileSystem(std::filesystem::path root);

    bool isSdCardInserted() override;
    void setMountEventCallback(CardStateChangeCallback callback) override;
    bool remount() override;
    bool exists(const char* path) override;
    bool rename(const char* oldPath, const char* newPath) override;
    bool mkdir(uint8_t hidden, const char* path, bool pFlag = true) override;
    bool remove(const char* path) override;
    bool removeDirWithFiles(const char* path) override;
    bool removeOnlyDirFiles(const char* path) override;
    size_t getFileSize(const char* path) override;
    size_t getFileSize(FileHandle fileHandle) override;
    size_t getFileAvailable(FileHandle fileHandle) override;
    std::tuple<bool, FileHandle> openFile(const char* filepath, FileOpenMode mode = kRead,
                                          FileHandle* fileHandle = nullptr) override;
    int32_t readFile(void* destBuf, size_t bufLen, FileHandle file) override;
    int32_t writeFile(const void* data, size_t dataSize, FileHandle fileHandle) override;
    bool seekFileCur(int offset, FileHandle fileHandle) override;
    bool seekFile(uint32_t pos, FileHandle fileHandle) override;
    void closeFile(FileHandle file, bool deleteOnClose = true) override;
    void endFile(FileHandle file) override;
    bool isFileOpen(FileHandle file) override;
    bool enableFastSeek(FileHandle fileHandle, uint32_t* clmtBuffer, uint32_t clmtElementCount,
                        uint32_t* outDatabaseSector = nullptr,
                        uint32_t* outSectorsPerCluster = nullptr) override;
    bool readSectorsAsync(uint8_t* buffer, uint32_t startSector, uint32_t sectorCount) override;
    bool pollAsyncRead(bool* outSuccess = nullptr) override;
    bool waitAsyncRead() override;
    bool isAsyncReadBusy() override;
    int createInstrumentsList(const char* path, char** list, uint8_t listLength,
                              uint32_t* sizeOut) override;
    int countContainedFiles(const char* path) override;
    int createFilesList(const char* path, uint8_t startLine, char** list, uint8_t listLength,
                        uint16_t maxUsedMemory, enListFileFilter filter = enListFileFilter_all,
                        uint16_t skipCount = 0, uint16_t maxFilesInSubdir = 0,
                        enListFileFilter folderSizeFilter = enListFileFilter_all) override;
    void listDirContents(const char* dirpath, DirContentType contentType,
                         std::function<bool(const char* name)> nameFilter,
                         char* namesBuffer, int namesBufferSize, int maxNameLen,
                         int& outNamesCount, char** fileList) override;
    int readNbFiles(const char* romPath) override;
    bool nesDir_open(const char* path) override;
    bool nesDir_readItem(char* path, uint8_t* isDir, uint8_t* isHid, uint32_t* size) override;
    void nesDir_close() override;

    const std::filesystem::path& root() const { return root_; }

private:
    struct Handle;
    std::filesystem::path resolve(const char* path) const;
    static bool matchesFilter(const std::filesystem::path& path, enListFileFilter filter);
    std::filesystem::path root_;
    CardStateChangeCallback mountCallback_ = nullptr;
    std::vector<std::filesystem::directory_entry> nesEntries_;
    size_t nesIndex_ = 0;
};
