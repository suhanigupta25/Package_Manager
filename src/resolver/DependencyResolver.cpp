#include "DependencyResolver.h"
#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::map<std::string, std::string>
DependencyResolver::readDependencies(
    const std::filesystem::path& packageJsonPath
) {
    std::ifstream file(packageJsonPath);

    if (!file.is_open()) {
        throw std::runtime_error("Could not open package.json");
    }

    json data = json::parse(file);

    if (!data.contains("dependencies")) {
        return {};
    }

    if (!data["dependencies"].is_object()) {
        throw std::runtime_error("Invalid dependencies field");
    }

    std::map<std::string, std::string> dependencies;

    for (auto it = data["dependencies"].begin();
         it != data["dependencies"].end(); ++it) {

        if (!it.value().is_string()) {
            throw std::runtime_error(
                "Invalid dependency version requirement"
            );
        }

        dependencies[it.key()] = it.value().get<std::string>();
    }

    return dependencies;
}

std::map<std::string, std::string>
DependencyResolver::readDependenciesFromMetadata(
    const json& packageMetadata,
    const std::string& version
) {
    if (!packageMetadata.contains("versions") ||
        !packageMetadata["versions"].is_object()) {
        throw std::runtime_error("Invalid npm package metadata");
    }

    const auto& versions = packageMetadata["versions"];

    if (!versions.contains(version)) {
        throw std::runtime_error(
            "Requested version not found in npm metadata: " + version
        );
    }

    const auto& versionData = versions[version];

    if (!versionData.is_object()) {
        throw std::runtime_error("Invalid version metadata");
    }

    if (!versionData.contains("dependencies")) {
        return {};
    }
    std::map<std::string, std::string> dependencies;

        for (auto it = versionData["dependencies"].begin();
            it != versionData["dependencies"].end(); ++it) {

            if (!it.value().is_string()) {
                throw std::runtime_error(
                    "Invalid dependency version requirement"
                );
            }

            dependencies[it.key()] = it.value().get<std::string>();
        }

        return dependencies;



}