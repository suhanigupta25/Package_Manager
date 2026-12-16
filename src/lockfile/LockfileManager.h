
#pragma once

#include <string>
#include <map>
#include <filesystem>
#include <nlohmann/json.hpp>

struct LockedPackage {
    std::string version;
    std::map<std::string, std::string> dependencies;
    std::string integrity;
};

class LockfileManager {
private:
    std::filesystem::path lockfilePath;

public:
    explicit LockfileManager(
        const std::filesystem::path& lockfilePath
    );

    std::map<std::string, LockedPackage> readPackages() const;

    void writePackages(
        const std::map<std::string, LockedPackage>& packages
    ) const;
};
