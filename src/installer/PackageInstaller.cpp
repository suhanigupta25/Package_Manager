
#include <string>
#include <iostream>
#include <cctype>

#include "PackageInstaller.h"
#include "HttpClient.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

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

// 2. Display metadata
void PackageInstaller::displayPackageMetadata(
    const json& versionData
) {
    if (!versionData.contains("dist") ||
        !versionData["dist"].is_object() ||
        !versionData["dist"].contains("tarball") ||
        !versionData["dist"]["tarball"].is_string()) {
        std::cerr << "Error: Tarball information missing.\n";
        return;
    }

    std::cout << "Tarball URL: "
              << versionData["dist"]["tarball"] << '\n';

    if (versionData.contains("license")) {
        std::cout << "License: "
                  << versionData["license"] << '\n';
    } else {
        std::cout << "License: Not specified\n";
    }
}

// 3. Install a specific version
void PackageInstaller::installVersion(
    const std::string& packageName,
    const std::string& packageVersion
) {
    std::string url =
        "https://registry.npmjs.org/" +
        packageName + "/" + packageVersion;

    std::string response = client.get(url);

    if (response.empty()) {
        std::cerr << "Error: Empty response from registry.\n";
        return;
    }

    try {
        json data = json::parse(response);

        if (!data.contains("dist") ||
            !data["dist"].is_object()) {
            std::cerr << "Error: Invalid package metadata.\n";
            return;
        }

        std::cout << "Package: " << packageName << '\n';
        std::cout << "Version: " << packageVersion << '\n';

        displayPackageMetadata(data);

    } catch (const json::exception& e) {
        std::cerr << "JSON Error: " << e.what() << '\n';
    }
}

// 4. Main installation coordinator
bool PackageInstaller::installPackage(
    const std::string& input
) {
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
        installVersion(packageName, packageVersion);
        return true;
    }

    std::string url =
        "https://registry.npmjs.org/" + packageName;

    std::string response = client.get(url);

    if (response.empty()) {
        std::cerr << "Error: Empty response from registry.\n";
        return false;
    }

    try {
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

        displayPackageMetadata(versionData);

    } catch (const json::exception& e) {
        std::cerr << "JSON Error: " << e.what() << '\n';
        return false;
    }

    return true;
}
