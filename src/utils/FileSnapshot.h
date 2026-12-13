#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

// Remembers a file's content. Unless keep() is called, the destructor puts
// the file back as it was (or deletes it if it did not exist). Use it
// around a change that has several steps, so a failure in the middle
// cannot leave the files out of step with each other.
class FileSnapshot {
public:
    explicit FileSnapshot(std::filesystem::path filePath)
        : path(std::move(filePath)) {
        std::ifstream input(path, std::ios::binary);

        if (input) {
            existed = true;
            content.assign(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
        }
    }

    FileSnapshot(const FileSnapshot&) = delete;
    FileSnapshot& operator=(const FileSnapshot&) = delete;

    ~FileSnapshot() {
        if (!kept) {
            restore();
        }
    }

    // The change is good: do not undo it.
    void keep() { kept = true; }

    void restore() noexcept {
        std::error_code error;

        if (!existed) {
            std::filesystem::remove(path, error);
            return;
        }

        // Write next to the file, then rename, so the restore is atomic.
        std::filesystem::path temporary = path;
        temporary += ".restore";

        {
            std::ofstream output(temporary, std::ios::binary);
            output << content;
        }

        std::filesystem::rename(temporary, path, error);
    }

private:
    std::filesystem::path path;
    std::string content;
    bool existed = false;
    bool kept = false;
};