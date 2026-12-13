
#pragma once

#include <string>

class IArchiveExtractor {
public:
    virtual ~IArchiveExtractor() = default;

    virtual void extract(
        const std::string& archivePath,
        const std::string& destinationPath
    ) = 0;
};
