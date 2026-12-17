#include "DesktopFileSystem.h"

#include <algorithm>
#include <cctype>
#include <utility>
#include <cstring>
#include <system_error>

struct DesktopFileSystem::Handle
{
    std::fstream stream;
    std::filesystem::path path;
    FileOpenMode mode = kRead;
};

DesktopFileSystem::DesktopFileSystem(std::filesystem::path root) : root_(std::move(root))
{
    std::error_code ec;
    std::filesystem::create_directories(root_, ec);
}

std::filesystem::path DesktopFileSystem::resolve(const char* path) const
{
    std::string relative = path ? path : "";
    while (!relative.empty() && (relative.front() == '/' || relative.front() == '\\'))
        relative.erase(relative.begin());
    return (root_ / std::filesystem::path(relative)).lexically_normal();
}

bool DesktopFileSystem::isSdCardInserted() { return true; }
void DesktopFileSystem::setMountEventCallback(CardStateChangeCallback callback) { mountCallback_ = callback; }
bool DesktopFileSystem::remount() { if (mountCallback_) mountCallback_(true); return true; }
bool DesktopFileSystem::exists(const char* path) { std::error_code ec; return std::filesystem::exists(resolve(path), ec); }

bool DesktopFileSystem::rename(const char* oldPath, const char* newPath)
{
    std::error_code ec; std::filesystem::rename(resolve(oldPath), resolve(newPath), ec); return !ec;
}
bool DesktopFileSystem::mkdir(uint8_t, const char* path, bool parents)
{
    std::error_code ec;
    return parents ? std::filesystem::create_directories(resolve(path), ec) || !ec
                   : std::filesystem::create_directory(resolve(path), ec) || !ec;
}
bool DesktopFileSystem::remove(const char* path) { std::error_code ec; return std::filesystem::remove(resolve(path), ec); }
bool DesktopFileSystem::removeDirWithFiles(const char* path) { std::error_code ec; return std::filesystem::remove_all(resolve(path), ec) > 0 && !ec; }
bool DesktopFileSystem::removeOnlyDirFiles(const char* path)
{
    std::error_code ec; auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return false;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
        std::filesystem::remove_all(entry.path(), ec);
    return !ec;
}
size_t DesktopFileSystem::getFileSize(const char* path) { std::error_code ec; auto n = std::filesystem::file_size(resolve(path), ec); return ec ? 0 : static_cast<size_t>(n); }
size_t DesktopFileSystem::getFileSize(FileHandle file) { auto* h = static_cast<Handle*>(file); if (!h) return 0; std::error_code ec; auto n = std::filesystem::file_size(h->path, ec); return ec ? 0 : static_cast<size_t>(n); }
size_t DesktopFileSystem::getFileAvailable(FileHandle file)
{
    auto* h = static_cast<Handle*>(file); if (!h || !h->stream) return 0;
    auto old = h->stream.tellg(); h->stream.clear(); h->stream.seekg(0, std::ios::end);
    auto end = h->stream.tellg(); h->stream.seekg(old);
    return end < old || old < 0 ? 0 : static_cast<size_t>(end - old);
}
std::tuple<bool, FileSystem::FileHandle> DesktopFileSystem::openFile(const char* path, FileOpenMode mode, FileHandle* existing)
{
    auto* h = existing ? static_cast<Handle*>(*existing) : nullptr;
    if (!h) h = new Handle();
    h->path = resolve(path); h->mode = mode;
    std::ios::openmode flags = std::ios::binary;
    switch (mode) {
        case kRead: flags |= std::ios::in; break;
        case kWriteOpen: flags |= std::ios::in | std::ios::out; break;
        case kWriteAppend: flags |= std::ios::out | std::ios::app; break;
        case kWriteCreateNew: flags |= std::ios::out | std::ios::trunc; break;
    }
    if (mode != kRead) { std::error_code ec; std::filesystem::create_directories(h->path.parent_path(), ec); }
    h->stream.open(h->path, flags);
    if (!h->stream.is_open()) { if (!existing || !*existing) delete h; return {false, nullptr}; }
    if (existing) *existing = h;
    return {true, h};
}
int32_t DesktopFileSystem::readFile(void* dst, size_t bytes, FileHandle file)
{
    auto* h = static_cast<Handle*>(file); if (!h || !h->stream || (!dst && bytes)) return -1;
    h->stream.read(static_cast<char*>(dst), static_cast<std::streamsize>(bytes));
    return static_cast<int32_t>(h->stream.gcount());
}
int32_t DesktopFileSystem::writeFile(const void* data, size_t bytes, FileHandle file)
{
    auto* h = static_cast<Handle*>(file); if (!h || !h->stream || (!data && bytes)) return -1;
    h->stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(bytes));
    return h->stream ? static_cast<int32_t>(bytes) : -1;
}
bool DesktopFileSystem::seekFileCur(int offset, FileHandle file)
{
    auto* h = static_cast<Handle*>(file); if (!h || !h->stream) return false;
    h->stream.clear();
    if (h->mode == kRead) h->stream.seekg(offset, std::ios::cur);
    else h->stream.seekp(offset, std::ios::cur);
    return !h->stream.fail();
}
bool DesktopFileSystem::seekFile(uint32_t pos, FileHandle file)
{
    auto* h = static_cast<Handle*>(file); if (!h || !h->stream) return false;
    h->stream.clear();
    if (h->mode == kRead) h->stream.seekg(pos, std::ios::beg);
    else h->stream.seekp(pos, std::ios::beg);
    return !h->stream.fail();
}
void DesktopFileSystem::closeFile(FileHandle file, bool deleteOnClose)
{
    auto* h = static_cast<Handle*>(file);
    if (!h) return;
    if (h->stream.is_open()) h->stream.close();
    h->stream.clear();
    if (deleteOnClose) delete h;
}
void DesktopFileSystem::endFile(FileHandle file) { auto* h = static_cast<Handle*>(file); if (h) h->stream.flush(); }
bool DesktopFileSystem::isFileOpen(FileHandle file) { auto* h = static_cast<Handle*>(file); return h && h->stream.is_open(); }
bool DesktopFileSystem::enableFastSeek(FileHandle, uint32_t*, uint32_t, uint32_t* db, uint32_t* cluster)
{
    if (db) *db = 0; if (cluster) *cluster = 0; return false;
}
bool DesktopFileSystem::readSectorsAsync(uint8_t*, uint32_t, uint32_t) { return false; }
bool DesktopFileSystem::pollAsyncRead(bool* ok) { if (ok) *ok = false; return true; }
bool DesktopFileSystem::waitAsyncRead() { return false; }
bool DesktopFileSystem::isAsyncReadBusy() { return false; }

bool DesktopFileSystem::matchesFilter(const std::filesystem::path& p, enListFileFilter f)
{
    if (f == enListFileFilter_all || f == enListFileFilter_folder) return true;
    auto ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    if (f == enListFileFilter_wave || f == enListFileFilter_wave_inst) return ext == ".wav" || ext == ".wave";
    if (f == enListFileFilter_firmware) return ext == ".ptf" || ext == ".hex";
    if (f == enListFileFilter_mod) return ext == ".mod";
    return false;
}
int DesktopFileSystem::createInstrumentsList(const char* path, char**, uint8_t, uint32_t* sizeOut)
{
    if (sizeOut) *sizeOut = 0; return countContainedFiles(path);
}
int DesktopFileSystem::countContainedFiles(const char* path)
{
    std::error_code ec; int count = 0;
    if (!std::filesystem::is_directory(resolve(path), ec)) return 0;
    for (const auto& e : std::filesystem::directory_iterator(resolve(path), ec)) if (e.is_regular_file(ec)) ++count;
    return count;
}
int DesktopFileSystem::createFilesList(const char* path, uint8_t, char**, uint8_t, uint16_t,
                                       enListFileFilter, uint16_t, uint16_t, enListFileFilter)
{
    return countContainedFiles(path);
}
void DesktopFileSystem::listDirContents(const char* path, DirContentType type,
    std::function<bool(const char*)> filter, char* names, int bufferSize, int maxLen,
    int& count, char** fileList)
{
    count = 0; if (!names || bufferSize <= 0 || maxLen <= 0) return;
    std::error_code ec; auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
        bool isDir = e.is_directory(ec);
        if ((type == kFolders) != isDir) continue;
        auto name = e.path().filename().string();
        if (filter && !filter(name.c_str())) continue;
        if ((count + 1) * maxLen > bufferSize) break;
        char* slot = names + count * maxLen;
        std::strncpy(slot, name.c_str(), static_cast<size_t>(maxLen - 1)); slot[maxLen - 1] = 0;
        if (fileList) fileList[count] = slot;
        ++count;
    }
}
int DesktopFileSystem::readNbFiles(const char* path) { return countContainedFiles(path); }
bool DesktopFileSystem::nesDir_open(const char* path)
{
    nesEntries_.clear(); nesIndex_ = 0; std::error_code ec;
    if (!std::filesystem::is_directory(resolve(path), ec)) return false;
    for (const auto& e : std::filesystem::directory_iterator(resolve(path), ec)) nesEntries_.push_back(e);
    return !ec;
}
bool DesktopFileSystem::nesDir_readItem(char* path, uint8_t* isDir, uint8_t* hidden, uint32_t* size)
{
    if (nesIndex_ >= nesEntries_.size()) return false;
    const auto& e = nesEntries_[nesIndex_++]; auto name = e.path().filename().string();
    if (path) std::strcpy(path, name.c_str());
    if (isDir) *isDir = e.is_directory() ? 1 : 0;
    if (hidden) *hidden = !name.empty() && name[0] == '.' ? 1 : 0;
    if (size) { std::error_code ec; auto n = e.is_regular_file(ec) ? e.file_size(ec) : 0; *size = ec ? 0 : static_cast<uint32_t>(n); }
    return true;
}
void DesktopFileSystem::nesDir_close() { nesEntries_.clear(); nesIndex_ = 0; }
