#include "DesktopFileSystem.h"

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

void runDesktopFileSystemTests()
{
    const auto root = std::filesystem::temp_directory_path() / "drama1_desktop_fs_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);

    DesktopFileSystem fs(root);
    assert(fs.isSdCardInserted());
    assert(fs.mkdir(0, "/Samples", true));

    const std::vector<int16_t> source{ -32768, -12000, 0, 12000, 32767 };
    auto [opened, writer] = fs.openFile("/Samples/test.raw", FileSystem::kWriteCreateNew);
    assert(opened && writer);
    assert(fs.writeFile(source.data(), source.size() * sizeof(int16_t), writer) ==
           static_cast<int32_t>(source.size() * sizeof(int16_t)));
    fs.endFile(writer);
    fs.closeFile(writer);

    auto [readOpened, reader] = fs.openFile("/Samples/test.raw", FileSystem::kRead);
    assert(readOpened && reader);
    assert(fs.getFileSize(reader) == source.size() * sizeof(int16_t));
    assert(fs.seekFile(sizeof(int16_t) * 2, reader));

    int16_t middle[2]{};
    assert(fs.readFile(middle, sizeof(middle), reader) == static_cast<int32_t>(sizeof(middle)));
    assert(middle[0] == 0 && middle[1] == 12000);

    // Desktop deliberately selects the firmware's blocking file-read path.
    assert(!fs.enableFastSeek(reader, nullptr, 0));
    assert(!fs.readSectorsAsync(nullptr, 0, 1));
    fs.closeFile(reader, false);
    auto [reopened, reused] = fs.openFile("/Samples/test.raw", FileSystem::kRead, &reader);
    assert(reopened && reused == reader);
    assert(fs.readFile(middle, sizeof(middle), reused) == static_cast<int32_t>(sizeof(middle)));
    assert(middle[0] == -32768 && middle[1] == -12000);
    fs.closeFile(reused);

    assert(fs.exists("/Samples/test.raw"));
    assert(fs.getFileSize("/Samples/test.raw") == source.size() * sizeof(int16_t));

    std::filesystem::remove_all(root, ec);
}
