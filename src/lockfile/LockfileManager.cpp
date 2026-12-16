
#include "LockfileManager.h"

#include <fstream>
#include <stdexcept>
#include <iostream>

using json = nlohmann::json;

LockfileManager::LockfileManager(
    const std::filesystem::path& lockfilePath
) : lockfilePath(lockfilePath) {}


std::map<std::string, LockedPackage>
LockfileManager::readPackages() const {

    // A missing lockfile is normal for a new project.
    if (!std::filesystem::exists(lockfilePath)) {
        return {};
    }

    std::ifstream file(lockfilePath);

    if (!file.is_open()) {
        throw std::runtime_error(
            "Could not open lockfile."
        );
    }

    json data;

    try {
        file >> data;
    }
    catch (const json::exception& e) {
        throw std::runtime_error(
            "Invalid lockfile JSON: " + std::string(e.what())
        );
    }
    

    if (!data.is_object() ||
        !data.contains("lockfileVersion") ||
        !data["lockfileVersion"].is_number_integer() ||
        data["lockfileVersion"] != 2 ||
        !data.contains("packages") ||
        !data["packages"].is_object()) {

        throw std::runtime_error(
            "Invalid lockfile structure or unsupported version."
        );
    }

    std::map<std::string, LockedPackage> packages;

    for (const auto& item : data["packages"].items()) {

        const std::string& packageName = item.key();
        const json& packageData = item.value();

        if (!packageData.is_object() ||
            !packageData.contains("version") ||
            !packageData["version"].is_string() ||
            packageData["version"].get<std::string>().empty() ||
            !packageData.contains("dependencies") ||
            !packageData["dependencies"].is_object() ||
            !packageData.contains("integrity") ||
            !packageData["integrity"].is_string() ||
            packageData["integrity"].get<std::string>().empty()
        ) {

            throw std::runtime_error(
                "Invalid lockfile entry for package: " + packageName
            );
        }

        LockedPackage package;

        package.version =
            packageData["version"].get<std::string>();

        package.integrity = packageData["integrity"].get<std::string>();

        for (const auto& dependency :
             packageData["dependencies"].items()) {

            if (!dependency.value().is_string()) {
                throw std::runtime_error(
                    "Invalid dependency requirement for package: " +
                    packageName
                );
            }

            package.dependencies[dependency.key()] =
                dependency.value().get<std::string>();
        }

        packages[packageName] = package;
    }

    return packages;
}


void LockfileManager::writePackages(
    const std::map<std::string, LockedPackage>& packages
) const {

    json data;

    data["lockfileVersion"] = 2;
    data["packages"] = json::object();

    for (const auto& item : packages) {

        const std::string& packageName = item.first;
        const LockedPackage& package = item.second;

        if (packageName.empty() || package.version.empty()) {
            throw std::invalid_argument(
                "Package name and version cannot be empty."
            );
        }

        data["packages"][packageName] = {
            {"version", package.version},
            {"dependencies", package.dependencies},
            {"integrity", package.integrity}
        };
    }

    // Write to a temporary file before replacing the existing lockfile.
    std::filesystem::path tempPath =
        lockfilePath.string() + ".tmp";

    {
        std::ofstream file(tempPath);

        if (!file.is_open()) {
            throw std::runtime_error(
                "Could not create temporary lockfile."
            );
        }

        file << data.dump(2) << '\n';

        if (!file) {
            file.close();
            std::filesystem::remove(tempPath);

            throw std::runtime_error(
                "Failed while writing temporary lockfile."
            );
        }
    }

    std::error_code error;

    std::filesystem::rename(tempPath, lockfilePath, error);

    if (error) {
        std::filesystem::remove(tempPath);

        throw std::runtime_error(
            "Could not update lockfile: " + error.message()
        );
    }
}
