#pragma once

#include <string>
#include <map>
#include <filesystem>
#include <nlohmann/json.hpp>

class ManifestManager {
private:
    std::filesystem::path manifestPath;

    nlohmann::json readManifest() const;
    void writeManifest(const nlohmann::json& manifest) const;

public:
    explicit ManifestManager(
        const std::filesystem::path& manifestPath
    );

    std::map<std::string, std::string> readDependencies() const;

    void addDependency(
        const std::string& packageName,
        const std::string& resolvedVersion
    );
};