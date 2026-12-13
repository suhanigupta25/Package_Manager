
#pragma once

#include <map>
#include <string>
#include <vector>

#include "InstallTransaction.h"
#include "utils/IHttpClient.h"
#include "IArchiveExtractor.h"

class PackageInstaller {
private:
    IHttpClient& client;
    IArchiveExtractor& extractor;

    void stageOne(
        const std::string& packageName,
        const std::string& packageVersion,
        InstallTransaction& transaction
    );

    bool isInstalledAtVersion(
        const std::string& packageName,
        const std::string& packageVersion
    );

public:
    PackageInstaller(
        IHttpClient& client,
        IArchiveExtractor& extractor
    );

    std::vector<std::string> stagePackages(
        const std::map<std::string, std::string>& packages,
        InstallTransaction& transaction
    );

    bool installResolvedPackages(
        const std::map<std::string, std::string>& packages
    );
};
