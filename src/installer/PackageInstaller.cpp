#include <string>
#include <iostream>
#include <fstream>
#include <filesystem>
#include "PackageInstaller.h"
#include "RegistryUrl.h"
#include <nlohmann/json.hpp>
#include <TempFile.h>
#include "Integrity.h"

using json = nlohmann::json;
namespace fs=std::filesystem;

PackageInstaller::PackageInstaller(
    IHttpClient& httpClient,
    IArchiveExtractor& archiveExtractor
) : client(httpClient), extractor(archiveExtractor) {}


void PackageInstaller::stageOne(
    const std::string& packageName,
    const std::string& packageVersion,
    const std::string& expectedIntegrity,
    InstallTransaction& transaction
) {
    // 1. Ask the registry where this exact version can be downloaded.
    std::string response = client.get(
        registryBaseUrl() + "/" + packageName + "/" + packageVersion
    );

    if (response.empty()) {
        throw std::runtime_error("Empty response from the registry.");
    }

    json data = json::parse(response);

    if (!data.contains("dist") || !data["dist"].is_object() ||
        !data["dist"].contains("tarball") ||
        !data["dist"]["tarball"].is_string()) {
        throw std::runtime_error("Tarball information is missing.");
    }

    std::string tarballUrl = data["dist"]["tarball"];

    std::cout << "Downloading tarball from: " << tarballUrl << '\n';

    // 2. Download into the work folder; the file is deleted afterwards.
    fs::path archivePath =
        transaction.downloadPath(packageName, packageVersion);

    fs::create_directories(archivePath.parent_path());

    TemporaryFile archiveCleanup(archivePath);
    if (!client.downloadFile(tarballUrl, archivePath.string())) {
    throw std::runtime_error(
        "Failed to download package tarball: " + tarballUrl
    );
}

    // Registry integrity is mandatory: never install an unverified tarball.
    // Always verify against the checksum supplied by the caller.
        // For locked installs, this comes from the lockfile.
    if (expectedIntegrity.empty()) {
        throw std::runtime_error(
            "Missing expected integrity for " +
            packageName + "@" + packageVersion
        );
    }

    verifyIntegrity(
        archivePath.string(),
        expectedIntegrity
    );

    // 3. Extract into the staging folder, not into node_modules.
    fs::path stagedPath = transaction.stagedPath(packageName);

    fs::create_directories(stagedPath);


    if (!extractor.extract(archivePath.string(), stagedPath.string())) {
        throw std::runtime_error("Extraction failed.");
    }

    // 4. Check what we got before it can reach node_modules.
    fs::path packageJson = stagedPath / "package.json";

    if (!fs::exists(packageJson)) {
        throw std::runtime_error("The package has no package.json.");
    }

    std::ifstream file(packageJson);
    json installed = json::parse(file);

    if (!installed.contains("version") || !installed["version"].is_string() ||
        installed["version"].get<std::string>() != packageVersion) {
        throw std::runtime_error(
            "The downloaded package is not version " + packageVersion + ".");
    }
}

std::vector<std::string> PackageInstaller::stagePackages(
    const std::map<std::string, std::string>& packages,
    const std::map<std::string, std::string>& integrities,
    InstallTransaction& transaction
) {
    std::vector<std::string> staged;

    for (const auto& package : packages) {
        const std::string& name = package.first;
        const std::string& version = package.second;

        if (isInstalledAtVersion(name, version)) {
            std::cout << "\nSkipping " << name << "@"
                      << version << " (already installed)\n";
            continue;
        }

        std::cout << "\nInstalling " << name << "@" << version << '\n';

        try {
            auto integrityIt = integrities.find(name);

            if (integrityIt == integrities.end() ||
                integrityIt->second.empty()) {
                throw std::runtime_error(
                    "Missing locked integrity for " + name + "@" + version
                );
            }
            stageOne(name, version, integrityIt->second, transaction);
        }
        catch (const std::exception& e) {
            throw std::runtime_error(
                "Could not install " + name + "@" + version + ": " + e.what());
        }

        staged.push_back(name);
    }

    return staged;
}

bool PackageInstaller::installResolvedPackages(
    const std::map<std::string, std::string>& packages,
    const std::map<std::string, std::string>& integrities
) {
    try {
        InstallTransaction transaction;

        std::vector<std::string> staged =
            stagePackages(packages, integrities, transaction);

        transaction.commit(staged);
        transaction.finish();

        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return false;
    }
}

bool PackageInstaller::isInstalledAtVersion(
    const std::string& packageName,
    const std::string& packageVersion
) {
    fs::path packageJsonPath =
        fs::path("node_modules") / packageName / "package.json";

    if (!fs::exists(packageJsonPath)) {
        return false;
    }

    try {
        std::ifstream file(packageJsonPath);

        if (!file.is_open()) {
            return false;
        }

        json packageData;
        file >> packageData;

        if (!packageData.contains("version") ||
            !packageData["version"].is_string()) {
            return false;
        }

        return packageData["version"].get<std::string>()
               == packageVersion;
    }
    catch (const std::exception&) {
        return false;
    }
}