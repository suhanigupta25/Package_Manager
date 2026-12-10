
#include <string>
#include <iostream>
#include <cctype>
#include <fstream>
#include <filesystem>
#include "PackageInstaller.h"
#include "HttpClient.h"
#include <nlohmann/json.hpp>
#include <ArchiveExtractor.h>
#include <TempFile.h>

using json = nlohmann::json;
namespace fs=std::filesystem;

HttpClient client;

// 1. Validate package name
bool PackageInstaller::isValidPackageName(
    const std::string& packageName
) {
    if (packageName.empty()) {
        std::cerr << "Error: Package name cannot be empty.\n";
        return false;
    }

    for (char c : packageName) {
        if (!std::isalnum(static_cast<unsigned char>(c)) &&
            c != '-') {
            std::cerr << "Error: Invalid character in package name.\n";
            return false;
        }
    }

    return true;
}

// 3. Install a specific version
bool PackageInstaller::installVersion(
    const std::string& packageName,
    const std::string& packageVersion
) {
    std::string url =
        "https://registry.npmjs.org/" +
        packageName + "/" + packageVersion;

    std::string response = client.get(url);

    if (response.empty()) {
        std::cerr << "Error: Empty response from registry.\n";
        return false;
    }

    try {
        json data = json::parse(response);

        if (!data.contains("dist") ||
            !data["dist"].is_object()) {
            std::cerr << "Error: Invalid package metadata.\n";
            return false;
        }

        std::cout << "Package: " << packageName << '\n';
        std::cout << "Version: " << packageVersion << '\n';

        return installFromMetadata(packageName, packageVersion, data);

    } catch (const json::exception& e) {
        std::cerr << "JSON Error: " << e.what() << '\n';
        return false;
    }
}

// 4. Main installation coordinator
bool PackageInstaller::installPackage(
    const std::string& input
) {
    try{
    std::string packageName;
    std::string packageVersion;

    size_t pos = input.find('@');

    if (pos == std::string::npos) {
        packageName = input;
    } else {
        packageName = input.substr(0, pos);
        packageVersion = input.substr(pos + 1);
    }

    if (!isValidPackageName(packageName)) {
        return false;
    }

    if (!packageVersion.empty()) {
        return installVersion(packageName, packageVersion);
    }

    std::string url =
        "https://registry.npmjs.org/" + packageName;

    std::string response = client.get(url);

    if (response.empty()) {
        std::cerr << "Error: Empty response from registry.\n";
        return false;
    }
    json data = json::parse(response);

        if (!data.contains("dist-tags") ||
            !data["dist-tags"].is_object() ||
            !data["dist-tags"].contains("latest") ||
            !data["dist-tags"]["latest"].is_string()) {
            std::cerr << "Error: Latest version not found.\n";
            return false;
        }

        std::string latestVersion =
            data["dist-tags"]["latest"];

        if (!data.contains("versions") ||
            !data["versions"].is_object() ||
            !data["versions"].contains(latestVersion)) {
            std::cerr << "Error: Version metadata not found.\n";
            return false;
        }

        auto versionData = data["versions"][latestVersion];

        std::cout << "Package: " << packageName << '\n';
        std::cout << "Latest version: " << latestVersion << '\n';

        return installFromMetadata(packageName, latestVersion, versionData);

    } catch (const json::exception& e) {
        std::cerr << "JSON Error: " << e.what() << '\n';
        return false;
    }
    catch (const std::exception& e) {
    std::cerr << "Installation error: " << e.what() << '\n';
    return false;
    }


}

bool PackageInstaller::installFromMetadata(
    const std::string& packageName,
    const std::string& packageVersion,
    const nlohmann::json& versionData
) {
    fs::path destination = fs::path("node_modules") / packageName;
    
    
    if (!versionData.contains("dist") ||
        !versionData["dist"].is_object() ||
        !versionData["dist"].contains("tarball") ||
        !versionData["dist"]["tarball"].is_string()) {
        std::cerr << "Error: Tarball information missing.\n";
        return false;
    }
    std::filesystem::create_directories(destination);
    std::string tarballUrl = versionData["dist"]["tarball"];

    std::cout << "Downloading tarball from: " << tarballUrl << '\n';

    std::string outputPath = packageName + "-" + packageVersion + ".tgz";
    TemporaryFile tempArchive(outputPath);
    client.downloadFile(tarballUrl, outputPath);

    ArchiveExtractor extractor;

    if (!extractor.extract(outputPath, destination.string())) {
        std::cerr << "Error: Extraction failed.\n";
        return false;
    }
    
    std::cout << "Downloaded tarball to: " << outputPath << '\n';

    return true;
}

bool PackageInstaller::installResolvedPackages(
    const std::map<std::string, std::string>& packages
) {
    for (const auto& package : packages) {
        const std::string& name = package.first;
        const std::string& version = package.second;

        if (isInstalledAtVersion(name, version)) {
            std::cout << "\nSkipping " << name << "@"
                      << version << " (already installed)\n";
            continue;
        }

        std::cout << "\nInstalling "
                  << name << "@" << version << '\n';

        if (!installVersion(name, version)) {
            return false;
        }
    }

    return true;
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