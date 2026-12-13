
#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>

class FileSnapshot {
public:
    explicit FileSnapshot(std::filesystem::path filePath)
        : path(std::move(filePath)) {

        std::error_code error;
        existed = std::filesystem::exists(path, error);

        if (error) {
            throw std::runtime_error(
                "Could not inspect file " + path.string() +
                ": " + error.message()
            );
        }

        if (!existed) {
            return;
        }

        std::ifstream input(path, std::ios::binary);

        if (!input.is_open()) {
            throw std::runtime_error(
                "File exists but cannot be opened for snapshot: " +
                path.string()
            );
        }

        content.assign(
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()
        );

        if (input.bad()) {
            throw std::runtime_error(
                "Could not completely read file for snapshot: " +
                path.string()
            );
        }
    }

    FileSnapshot(const FileSnapshot&) = delete;
    FileSnapshot& operator=(const FileSnapshot&) = delete;

    ~FileSnapshot() {
        if (!kept && !restored) {
            if (!restore()) {
                std::cerr
                    << "CRITICAL: Could not restore file snapshot: "
                    << path << '\n';
            }
        }
    }

    void keep() {
        kept = true;
    }

    // Returns false instead of silently ignoring a restoration failure.
    bool restore() noexcept {
        if (restored || kept) {
            return true;
        }

        std::error_code error;

        if (!existed) {
            std::filesystem::remove(path, error);

            if (error) {
                return false;
            }

            restored = true;
            return true;
        }

        static std::atomic<unsigned long long> counter{0};

        const auto timestamp =
            std::chrono::steady_clock::now()
                .time_since_epoch()
                .count();

        std::filesystem::path temporary = path;
        temporary += ".restore-" + std::to_string(timestamp) +
                     "-" + std::to_string(counter.fetch_add(1));

        {
            std::ofstream output(
                temporary,
                std::ios::binary | std::ios::trunc
            );

            if (!output.is_open()) {
                return false;
            }

            output.write(
                content.data(),
                static_cast<std::streamsize>(content.size())
            );

            output.flush();

            if (!output) {
                output.close();

                std::error_code cleanupError;
                std::filesystem::remove(temporary, cleanupError);
                return false;
            }
        }

        // On the target POSIX platform, rename replaces the destination
        // atomically when source and destination are on the same filesystem.
        std::filesystem::rename(temporary, path, error);

        if (error) {
            std::error_code cleanupError;
            std::filesystem::remove(temporary, cleanupError);
            return false;
        }

        restored = true;
        return true;
    }

private:
    std::filesystem::path path;
    std::string content;

    bool existed = false;
    bool kept = false;
    bool restored = false;
};
