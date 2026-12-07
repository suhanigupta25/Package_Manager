#include "ManifestManager.h"

#include <fstream>
#include <stdexcept>

ManifestManager::ManifestManager(
    const std::filesystem::path& manifestPath
) : manifestPath(manifestPath) {}


nlohmann::json ManifestManager::readManifest() const {
    if (!std::filesystem::exists(manifestPath)) {
        throw std::runtime_error(
            "Manifest file not found: " + manifestPath.string()
        );
    }

    std::ifstream file(manifestPath);

    if (!file.is_open()) {
        throw std::runtime_error(
            "Could not open manifest file."
        );
    }

    nlohmann::json manifest;

    try {
        file >> manifest;
    }
    catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(
            "Invalid manifest JSON: " + std::string(e.what())
        );
    }

    if (!manifest.is_object()) {
        throw std::runtime_error(
            "Manifest must contain a JSON object."
        );
    }

    return manifest;
}


void ManifestManager::writeManifest(
    const nlohmann::json& manifest
) const {
    // Write to a temporary file first so a failed write
    // does not corrupt the existing manifest.
    std::filesystem::path tempPath =
        manifestPath.string() + ".tmp";

    {
        std::ofstream file(tempPath);

        if (!file.is_open()) {
            throw std::runtime_error(
                "Could not create temporary manifest file."
            );
        }

        file << manifest.dump(2) << '\n';

        if (!file) {
            file.close();
            std::filesystem::remove(tempPath);

            throw std::runtime_error(
                "Failed while writing temporary manifest."
            );
        }
    }

    std::error_code error;

    // On the target Linux environment, rename replaces
    // the existing destination atomically.
    std::filesystem::rename(tempPath, manifestPath, error);

    if (error) {
        std::filesystem::remove(tempPath);

        throw std::runtime_error(
            "Could not update manifest: " + error.message()
        );
    }
}


std::map<std::string, std::string>
ManifestManager::readDependencies() const {
    nlohmann::json manifest = readManifest();

    std::map<std::string, std::string> dependencies;

    if (!manifest.contains("dependencies")) {
        return dependencies;
    }

    if (!manifest["dependencies"].is_object()) {
        throw std::runtime_error(
            "'dependencies' must be a JSON object."
        );
    }

    for (auto it = manifest["dependencies"].begin();
         it != manifest["dependencies"].end(); ++it) {

        if (!it.value().is_string()) {
            throw std::runtime_error(
                "Invalid version requirement for package: " + it.key()
            );
        }

        dependencies[it.key()] = it.value().get<std::string>();
    }

    return dependencies;
}


void ManifestManager::addDependency(
    const std::string& packageName,
    const std::string& resolvedVersion
) {
    if (packageName.empty() || resolvedVersion.empty()) {
        throw std::invalid_argument(
            "Package name and version cannot be empty."
        );
    }

    nlohmann::json manifest = readManifest();

    if (!manifest.contains("dependencies")) {
        manifest["dependencies"] = nlohmann::json::object();
    }

    if (!manifest["dependencies"].is_object()) {
        throw std::runtime_error(
            "'dependencies' must be a JSON object."
        );
    }

    // Our chosen default: save a caret range.
    manifest["dependencies"][packageName] =
        "^" + resolvedVersion;

    writeManifest(manifest);
}