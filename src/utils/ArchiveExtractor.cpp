#include "ArchiveExtractor.h"

#include <archive.h>
#include <archive_entry.h>

#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace fs = std::filesystem;

bool ArchiveExtractor::extract(
    const std::string& archivePath,
    const std::string& destinationPath
) {
    struct archive* rawReader = archive_read_new();

    if (!rawReader) {
        throw std::runtime_error("Could not create archive reader.");
    }

    auto reader = std::unique_ptr<struct archive,
        decltype(&archive_read_free)>(
            rawReader, archive_read_free
        );

    archive_read_support_filter_gzip(reader.get());
    archive_read_support_format_tar(reader.get());

    if (archive_read_open_filename(
            reader.get(), archivePath.c_str(), 10240) != ARCHIVE_OK) {
        throw std::runtime_error(archive_error_string(reader.get()));
    }

    fs::path destination = fs::absolute(destinationPath).lexically_normal();
    fs::create_directories(destination);

    struct archive* rawWriter = archive_write_disk_new();

    if (!rawWriter) {
        throw std::runtime_error("Could not create archive writer.");
    }

    auto writer = std::unique_ptr<struct archive,
        decltype(&archive_write_free)>(
            rawWriter, archive_write_free
        );

    archive_write_disk_set_options(
        writer.get(),
        ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM
    );

    struct archive_entry* entry;

    while (archive_read_next_header(reader.get(), &entry) == ARCHIVE_OK) {

        const char* originalPath = archive_entry_pathname(entry);

        if (!originalPath) {
            throw std::runtime_error("Archive contains an invalid path.");
        }

        fs::path relativePath(originalPath);

        if (relativePath.is_absolute()) {
            throw std::runtime_error("Absolute archive path rejected.");
        }

        for (const auto& part : relativePath) {
            if (part == "..") {
                throw std::runtime_error("Unsafe archive path rejected.");
            }
        }

        // Remove the leading "package/" directory.
        auto it = relativePath.begin();

        if (it == relativePath.end() || *it != "package") {
            throw std::runtime_error("Unexpected archive structure.");
        }

        ++it;

        fs::path outputRelative;

        for (; it != relativePath.end(); ++it) {
            outputRelative /= *it;
        }

        if (outputRelative.empty()) {
            archive_read_data_skip(reader.get());
            continue;
        }

        if (archive_entry_filetype(entry) != AE_IFREG &&
            archive_entry_filetype(entry) != AE_IFDIR) {
            throw std::runtime_error("Unsupported archive entry type.");
        }

        fs::path outputPath =
            (destination / outputRelative).lexically_normal();

        auto relativeCheck = outputPath.lexically_relative(destination);

        if (relativeCheck.empty() || *relativeCheck.begin() == "..") {
            throw std::runtime_error("Archive path escapes destination.");
        }

        archive_entry_set_pathname(entry, outputPath.c_str());

        if (archive_write_header(writer.get(), entry) != ARCHIVE_OK) {
            throw std::runtime_error(archive_error_string(writer.get()));
        }

        const void* buffer;
        size_t size;
        la_int64_t offset;

        while (true) {
            int result = archive_read_data_block(
                reader.get(), &buffer, &size, &offset
            );

            if (result == ARCHIVE_EOF) break;

            if (result != ARCHIVE_OK) {
                throw std::runtime_error(archive_error_string(reader.get()));
            }

            if (archive_write_data_block(
                    writer.get(), buffer, size, offset) != ARCHIVE_OK) {
                throw std::runtime_error(archive_error_string(writer.get()));
            }
        }

        archive_write_finish_entry(writer.get());
    }

    return true;
}