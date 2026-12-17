#include "DesktopFileSystem.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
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
        case kWriteOpen:
            flags |= std::ios::in | std::ios::out;
            if (!std::filesystem::exists(h->path)) {
                std::ofstream create(h->path, std::ios::binary);
                create.close();
            }
            break;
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
    const std::string name = p.filename().string();
    if ((!name.empty() && name[0] == '.') || name == "__MACOSX") return false;
    std::error_code ec;
    const bool isDir = std::filesystem::is_directory(p, ec);
    if (f == enListFileFilter_all) return true;
    if (f == enListFileFilter_folder) return isDir;
    if (isDir) return false;
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const auto ends = [&lower](const char* ext) {
        const std::string suffix(ext);
        return lower.size() >= suffix.size() &&
               lower.compare(lower.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    switch (f) {
        case enListFileFilter_wave: return ends(".wav");
        case enListFileFilter_wave_inst: return ends(".wav") || ends(".pti");
        case enListFileFilter_firmware:
            return (ends(".ptf") && lower.rfind("polyendtrac", 0) == 0) ||
                   (ends(".hex") && lower.rfind("mt", 0) == 0);
        case enListFileFilter_mod: return lower.find(".mod") != std::string::npos ||
                                          lower.find(".it") != std::string::npos;
        case enListFileFilter_game: return lower.find(".nes") != std::string::npos;
        default: return false;
    }
}
int DesktopFileSystem::createInstrumentsList(const char* path, char** list,
                                                uint8_t listLength, uint32_t* sizeOut)
{
    std::error_code ec;
    const auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return kListError;
    int found = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec || !entry.is_regular_file(ec) || !matchesFilter(entry.path(), enListFileFilter_wave_inst))
            continue;
        const std::string filename = entry.path().filename().string();
        if (filename.size() < 6) continue;
        std::string lower = filename;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (lower.size() < 4 || lower.compare(lower.size() - 4, 4, ".pti") != 0) continue;
        size_t pos = 0;
        if (!std::isdigit(static_cast<unsigned char>(filename[pos]))) continue;
        int slot = filename[pos++] - '0';
        if (pos < filename.size() && std::isdigit(static_cast<unsigned char>(filename[pos])))
            slot = slot * 10 + filename[pos++] - '0';
        if (pos >= filename.size() || filename[pos++] != ' ' || slot < 1 || slot > 48) continue;
        --slot;
        if (list[slot] != nullptr) continue;
        const size_t labelLength = filename.size() - pos - 4;
        list[slot] = new char[labelLength + 1];
        std::memcpy(list[slot], filename.data() + pos, labelLength);
        list[slot][labelLength] = 0;
        if (sizeOut) *sizeOut += static_cast<uint32_t>(entry.file_size(ec));
        ++found;
        if (found >= listLength) break;
    }
    return found;
}
int DesktopFileSystem::countContainedFiles(const char* path)
{
    std::error_code ec;
    const auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return 0;
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        const auto name = entry.path().filename().string();
        if ((!name.empty() && name[0] == '.') || name == "__MACOSX") continue;
        if (entry.is_directory(ec)) { ++count; continue; }
        if (entry.is_regular_file(ec) && matchesFilter(entry.path(), enListFileFilter_wave)) ++count;
    }
    return count;
}
int DesktopFileSystem::createFilesList(const char* path, uint8_t startLine, char** list,
    uint8_t listLength, uint16_t maxUsedMemory, enListFileFilter filter,
    uint16_t skipCount, uint16_t maxFilesInSubdir, enListFileFilter folderSizeFilter)
{
    if (!list) return kListError;
    for (uint8_t i = 0; i < listLength; ++i) {
        if (list[i]) { delete[] list[i]; list[i] = nullptr; }
    }
    int n = startLine;
    if (maxUsedMemory < 255) return n;
    std::error_code ec;
    const auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return kListError;
    uint32_t memoryUsed = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec || n >= listLength || memoryUsed > maxUsedMemory - 255) break;
        if (!matchesFilter(entry.path(), filter)) continue;
        if (skipCount) { --skipCount; continue; }
        const std::string name = entry.path().filename().string();
        const bool isDir = entry.is_directory(ec);
        size_t len = name.size() + (isDir ? 2 : 1);
        if (memoryUsed + len > maxUsedMemory) break;
        list[n] = new char[len];
        memoryUsed += static_cast<uint32_t>(len);
        if (isDir) {
            std::snprintf(list[n], len, "/%s", name.c_str());
            if (maxFilesInSubdir) {
                int childCount = 0;
                std::error_code childEc;
                for (const auto& child : std::filesystem::directory_iterator(entry.path(), childEc))
                    if (!childEc && matchesFilter(child.path(), folderSizeFilter)) ++childCount;
                if (childCount > maxFilesInSubdir) {
                    delete[] list[n]; list[n] = nullptr;
                    memoryUsed -= static_cast<uint32_t>(len);
                    uint32_t offset = 0;
                    while (childCount > 0 && n < listLength - 1) {
                        const int last = static_cast<int>(offset + maxFilesInSubdir);
                        const int pageEnd = std::min(childCount, static_cast<int>(maxFilesInSubdir));
                        const size_t pageLen = name.size() + 20;
                        if (memoryUsed + pageLen > maxUsedMemory) break;
                        list[n] = new char[pageLen];
                        std::snprintf(list[n], pageLen, "/%s (%u-%u)", name.c_str(),
                                      static_cast<unsigned>(offset + 1),
                                      static_cast<unsigned>(offset + pageEnd));
                        memoryUsed += static_cast<uint32_t>(pageLen);
                        childCount -= pageEnd;
                        offset += maxFilesInSubdir;
                        ++n;
                    }
                    continue;
                }
            }
        } else {
            std::memcpy(list[n], name.c_str(), name.size() + 1);
        }
        ++n;
    }
    return n;
}
void DesktopFileSystem::listDirContents(const char* path, DirContentType type,
    std::function<bool(const char* name)> filter, char* names, int bufferSize, int maxLen,
    int& count, char** fileList)
{
    const int requested = count;
    count = 0;
    if (!names || !fileList || bufferSize <= 0 || maxLen <= 0 || requested <= 0) return;
    std::error_code ec;
    const auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return;
    int used = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec || count >= requested) break;
        const bool isDir = entry.is_directory(ec);
        if ((type == kFolders) != isDir) continue;
        const std::string name = entry.path().filename().string();
        if ((!name.empty() && name[0] == '.') || name == "__MACOSX") continue;
        if (filter && !filter(name.c_str())) continue;
        const int prefix = isDir ? 1 : 0;
        const int bytes = static_cast<int>(name.size()) + prefix + 1;
        if (static_cast<int>(name.size()) + prefix + 1 > maxLen || used + bytes > bufferSize) break;
        fileList[count] = names + used;
        if (isDir) names[used++] = '/';
        std::memcpy(names + used, name.c_str(), name.size() + 1);
        used += static_cast<int>(name.size()) + 1;
        ++count;
    }
    std::sort(fileList, fileList + count,
              [](const char* a, const char* b) { return std::strcmp(a, b) < 0; });
}
int DesktopFileSystem::readNbFiles(const char* path)
{
    std::error_code ec;
    const auto dir = resolve(path);
    if (!std::filesystem::is_directory(dir, ec)) return 0;
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        const auto name = entry.path().filename().string();
        if (!name.empty() && name[0] == '.') continue;
        if (entry.is_directory(ec) || entry.is_regular_file(ec)) ++count;
    }
    return count;
}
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
