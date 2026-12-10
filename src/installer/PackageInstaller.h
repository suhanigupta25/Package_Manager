#pragma once

#include <string>
#include <map>
#include <nlohmann/json.hpp>

class PackageInstaller {
private:
    bool isValidPackageName(const std::string& packageName);

    bool installVersion(
        const std::string& packageName,
        const std::string& packageVersion
    );
    bool installFromMetadata(
    const std::string& packageName,
    const std::string& packageVersion,
    const nlohmann::json& versionData
);

    bool isInstalledAtVersion(
    const std::string& packageName,
    const std::string& packageVersion
);

public:
    bool installPackage(const std::string& input);

    bool installResolvedPackages(
    const std::map<std::string, std::string>& packages
);
    
};