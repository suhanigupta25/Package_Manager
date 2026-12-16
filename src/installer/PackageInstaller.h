
#pragma once

#include <map>
#include <string>
#include <vector>

#include "InstallTransaction.h"
#include "IHttpClient.h"
#include "IArchiveExtractor.h"

class PackageInstaller {
private:
    IHttpClient& client;
    IArchiveExtractor& extractor;

    void stageOne(
        const std::string& packageName,
        const std::string& packageVersion,
        const std::string& expectedIntegrity,
        InstallTransaction& transaction
       
    );

    bool isInstalledAtVersion(
        const std::string& packageName,
        const std::string& packageVersion
    );
    using IntegrityMap = std::map<std::string, std::string>;


public:
    PackageInstaller(
        IHttpClient& client,
        IArchiveExtractor& extractor
    );

    std::vector<std::string> stagePackages(
    const std::map<std::string, std::string>& packages,
    const std::map<std::string, std::string>& integrities,
    InstallTransaction& transaction
);

    bool installResolvedPackages(
        const std::map<std::string, std::string>& packages,
            const std::map<std::string, std::string>& integrities
        
    );
};
