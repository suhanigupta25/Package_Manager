#include <vector>
#include <algorithm>
#include <stdexcept>
#include <cctype>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <string>
#include <exception>
#include "cli/CommandParser.h"
#include "installer/PackageInstaller.h"
#include "HttpClient.h"
#include "DependencyResolver.h"
#include <nlohmann/json.hpp>
#include "manifest/ManifestManager.h"
#include "security/AuditReport.h"
#include "security/InstalledPackages.h"
#include "lockfile/LockfileManager.h"
#include "security/OsvClient.h"
#include <cstdlib>

bool isSafePackageName(const std::string& name) {
    if (name.empty() || name == "." || name == "..") {
        return false;
    }

    for (unsigned char ch : name) {
        if (!std::isalnum(ch) && ch != '-' && ch != '_' && ch != '.') {
            return false;
        }
    }

    return true;
}

// "express", "express@4.21.2" or "express@^4.0.0".
struct PackageSpec {
    std::string name;
    std::string requirement;
};

PackageSpec parsePackageSpec(const std::string& argument) {
    size_t at = argument.find('@');

    PackageSpec spec;
    spec.name = argument.substr(0, at);
    spec.requirement =
        (at == std::string::npos) ? "*" : argument.substr(at + 1);

    if (!isSafePackageName(spec.name)) {
        throw std::runtime_error("Invalid package name: " + argument);
    }

    if (spec.requirement.empty()) {
        throw std::runtime_error("Missing version after '@': " + argument);
    }

    return spec;
}

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    ParsedCommand parsedCommand = CommandParser::parse(argc, argv);

    if (parsedCommand.command == "") {
        std::cerr << "Error: No command provided. Use 'safepkg help'.\n";
        return 1;
    }

    std::string command = parsedCommand.command;

    if (command == "init") {
        if(parsedCommand.arguments.size() > 0) {
            std::cerr << "Error: 'init' command does not take any arguments.\n";
            return 1;
        }
        //manifest is the path of the json file where it is stred in computer
        fs::path manifest = "safepkg.json";

        if (fs::exists(manifest)) {
            std::cerr << "Error: Project already initialized.\n";
            return 1;
        }

        std::ofstream file(manifest);

        if (!file) {
            std::cerr << "Error: Could not create safepkg.json\n";
            return 1;
        }

        file << R"({
  "name": "my-project",
  "version": "1.0.0",
  "dependencies": {}
})" << '\n';

        file.close();

        std::cout << "Initialized a new project!\n";
        return 0;
    }
    
        
    
else if (command == "install") {

    try {
        ManifestManager manifestManager("safepkg.json");
        LockfileManager lockfileManager("safepkg-lock.json");

        DependencyResolver resolver;
        PackageInstaller installer;

        // Read current project requirements.
        auto directDependencies = manifestManager.readDependencies();

        // CASE 1: No arguments + existing lockfile.
        // Install exactly what the lockfile specifies.
        if (parsedCommand.arguments.empty() &&
            fs::exists("safepkg-lock.json")) {

            std::cout << "Reading lockfile...\n";

            auto lockedPackages = lockfileManager.readPackages();

            resolver.validateLockedPackages(
                directDependencies,
                lockedPackages
            );

            std::map<std::string, std::string> lockedVersions;

            for (const auto& package : lockedPackages) {
                lockedVersions[package.first] =
                    package.second.version;
            }

            std::cout << "Lockfile validated successfully.\n";
            std::cout << "Installing locked versions...\n";

            if (!installer.installResolvedPackages(lockedVersions)) {
                throw std::runtime_error(
                    "Installation of locked packages failed."
                );
            }

            std::cout << "\nInstallation completed successfully!\n";
            return 0;
        }

        // CASE 2: Explicit package arguments OR no lockfile.
        // Resolve a fresh dependency graph.
        std::vector<std::string> requestedNames;

        for (const std::string& argument : parsedCommand.arguments) {
            PackageSpec spec = parsePackageSpec(argument);

            directDependencies[spec.name] = spec.requirement;
            requestedNames.push_back(spec.name);
        }

        // Cache metadata so we don't fetch it again while
        // constructing the lockfile.
        HttpClient httpClient;

        std::map<std::string, nlohmann::json> metadataCache;

        DependencyResolver::MetadataProvider fetchMetadata =
            [&httpClient, &metadataCache](
                const std::string& name
            ) {
                auto cached = metadataCache.find(name);

                if (cached != metadataCache.end()) {
                    return cached->second;
                }

                std::string response = httpClient.get(
                    "https://registry.npmjs.org/" + name
                );

                if (response.empty()) {
                    throw std::runtime_error(
                        "Failed to fetch metadata for " + name
                    );
                }

                nlohmann::json metadata =
                    nlohmann::json::parse(response);

                metadataCache[name] = metadata;

                return metadata;
            };

        std::cout << "Resolving dependencies...\n";

        auto resolvedPackages =
            resolver.resolve(directDependencies, fetchMetadata);

        // Construct the complete lockfile from the exact
        // versions selected by the resolver.
        std::map<std::string, LockedPackage> newLockfile;

        for (const auto& package : resolvedPackages) {

            const std::string& name = package.first;
            const std::string& version = package.second;

            LockedPackage lockedPackage;

            lockedPackage.version = version;

            lockedPackage.dependencies =
                resolver.readDependenciesFromMetadata(
                    metadataCache.at(name),
                    version
                );

            newLockfile[name] = lockedPackage;
        }

        // Install all resolved packages.
        if (!installer.installResolvedPackages(resolvedPackages)) {
            throw std::runtime_error(
                "Package installation failed."
            );
        }

        // Update direct dependencies in the manifest.
        for (const std::string& name : requestedNames) {
            manifestManager.addDependency(
                name,
                resolvedPackages.at(name)
            );
        }

        // Persist the new resolved dependency graph.
        lockfileManager.writePackages(newLockfile);

        std::cout << "\nManifest and lockfile updated successfully!\n";
        std::cout << "Installation completed successfully!\n";

        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "Installation failed: "
                  << e.what() << '\n';
        return 1;
    }
}

    
    else if (command == "audit") {

        if (!parsedCommand.arguments.empty()) {
            std::cerr << "Usage: safepkg audit\n";
            return 1;
        }

        try {
            std::vector<InstalledPackage> packages =
                readInstalledPackages("node_modules");

            if (packages.empty()) {
                std::cout << "No packages installed.\n";
                return 0;
            }

            std::cout << "Auditing " << packages.size()
                      << " installed packages...\n";

            // SAFEPKG_OSV_URL lets tests point the command at a local server.
            const char* override = std::getenv("SAFEPKG_OSV_URL");
            std::string baseUrl =
                override ? override : "https://api.osv.dev";

            HttpClient httpClient;

            OsvClient osv(
                [&httpClient](const std::string& url,
                              const std::string& body) {
                    return httpClient.postJson(url, body);
                },
                [&httpClient](const std::string& url) {
                    return httpClient.getJson(url);
                },
                baseUrl
            );

            AuditResult result = osv.findVulnerabilities(packages);

            std::cout << formatAuditReport(result, packages.size());

            return countVulnerabilities(result) > 0 ? 1 : 0;
        }
        catch (const std::exception& e) {
            std::cerr << "Audit failed: " << e.what() << '\n';
            return 2;
        }
    }

    else if (command == "list") {

    if (!parsedCommand.arguments.empty()) {
        std::cerr << "Usage: safepkg list\n";
        return 1;
    }

    fs::path nodeModules = "node_modules";

    if (!fs::exists(nodeModules) || !fs::is_directory(nodeModules)) {
        std::cout << "No packages installed.\n";
        return 0;
    }

    std::vector<std::pair<std::string, std::string>> packages;

    for (const auto& entry : fs::directory_iterator(nodeModules)) {

        if (!entry.is_directory()) {
            continue;
        }

        fs::path packageJsonPath = entry.path() / "package.json";

        if (!fs::exists(packageJsonPath)) {
            continue;
        }

        try {
            std::ifstream file(packageJsonPath);

            if (!file.is_open()) {
                continue;
            }

            nlohmann::json packageData;
            file >> packageData;

            if (packageData.contains("name") &&
                packageData.contains("version") &&
                packageData["name"].is_string() &&
                packageData["version"].is_string()) {

                packages.push_back({
                    packageData["name"].get<std::string>(),
                    packageData["version"].get<std::string>()
                });
            }
        }
        catch (const std::exception&) {
            std::cerr << "Warning: Could not read "
                      << packageJsonPath << '\n';
        }
    }

    std::sort(packages.begin(), packages.end());

    if (packages.empty()) {
        std::cout << "No packages installed.\n";
        return 0;
    }

    std::cout << "\nInstalled packages:\n";

    for (const auto& [name, version] : packages) {
        std::cout << "  " << name << "@" << version << '\n';
    }

    std::cout << "\nTotal: " << packages.size() << " packages\n";

    return 0;
}

    else if (command == "uninstall") {

    if (parsedCommand.arguments.size() != 1) {
        std::cerr << "Usage: safepkg uninstall <package-name>\n";
        return 1;
    }

    const std::string packageName = parsedCommand.arguments[0];

    if (!isSafePackageName(packageName)) {
        std::cerr << "Invalid package name.\n";
        return 1;
    }

    fs::path manifestPath = "safepkg.json";
    fs::path packagePath = fs::path("node_modules") / packageName;

    try {
        // 1. Read the manifest.
        if (!fs::exists(manifestPath)) {
            throw std::runtime_error("Project is not initialized.");
        }

        std::ifstream file(manifestPath);

        if (!file.is_open()) {
            throw std::runtime_error("Could not open safepkg.json.");
        }

        nlohmann::json manifest;
        file >> manifest;
        file.close();

        // 2. Check whether this is a direct dependency.
        if (!manifest.contains("dependencies") ||
            !manifest["dependencies"].is_object() ||
            !manifest["dependencies"].contains(packageName)) {

            std::cerr << packageName
                      << " is not a direct dependency.\n";
            return 1;
        }

        // 3. Prepare the updated manifest.
        manifest["dependencies"].erase(packageName);

        fs::path tempPath = manifestPath.string() + ".tmp";

        {
            std::ofstream tempFile(tempPath);

            if (!tempFile.is_open()) {
                throw std::runtime_error(
                    "Could not create temporary manifest."
                );
            }

            tempFile << manifest.dump(2) << '\n';

            if (!tempFile) {
                throw std::runtime_error(
                    "Failed to write temporary manifest."
                );
            }
        }

        // 4. Remove the installed package.
        std::error_code error;

        if (fs::exists(packagePath)) {
            fs::remove_all(packagePath, error);
        }

        if (error) {
            fs::remove(tempPath);
            throw std::runtime_error(
                "Could not remove package: " + error.message()
            );
        }

        // 5. Replace the old manifest.
        fs::rename(tempPath, manifestPath, error);

        if (error) {
            fs::remove(tempPath);
            throw std::runtime_error(
                "Could not update manifest: " + error.message()
            );
        }

        std::cout << "Successfully uninstalled "
                  << packageName << ".\n";
    }
    catch (const std::exception& e) {
        std::cerr << "Uninstallation failed: "
                  << e.what() << '\n';
        return 1;
    }

    return 0;
}

        
    else{
        std::cerr << "Unknown command: " << command << '\n';
        return 1;
    }
}
