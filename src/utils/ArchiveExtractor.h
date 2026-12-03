#pragma once

#include <string>

class ArchiveExtractor {
public:
    bool extract(
        const std::string& archivePath,
        const std::string& destinationPath
    );
};