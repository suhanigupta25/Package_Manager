
#pragma once

#include <string>
#include "IArchiveExtractor.h"

class ArchiveExtractor : public IArchiveExtractor {
public:
    bool extract(
        const std::string& archivePath,
        const std::string& destinationPath
    ) override;
};
