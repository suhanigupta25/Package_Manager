#pragma once

#include <string>
#include <map>
#include <filesystem>
#include <nlohmann/json.hpp>

class DependencyResolver {
private:
    std::map<std::string, std::string> readDependencies(
        const std::filesystem::path& packageJsonPath
    );
    std::map<std::string, std::string> readDependenciesFromMetadata(
    const nlohmann::json& packageMetadata,
    const std::string& version
    );
};