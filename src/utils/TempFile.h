#pragma once

#include <filesystem>
#include <system_error>

class TemporaryFile {
private:
    std::filesystem::path path;

public:
    explicit TemporaryFile(const std::filesystem::path& filePath)
        : path(filePath) {}

    // Prevent multiple objects from trying to delete the same file.
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    ~TemporaryFile() {
        std::error_code error;
        std::filesystem::remove(path, error);
    }
};