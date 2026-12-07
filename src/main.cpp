#include <vector>
#include <algorithm>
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

        if (parsedCommand.arguments.size() != 1) {
            std::cerr << "Usage: safepkg install <package-name>\n";
            return 1;
        }

        const std::string packageInput = parsedCommand.arguments[0];

        // For now, support package names without an explicit version.
        // We'll add package@version parsing in the next step.
        if (packageInput.find('@') != std::string::npos) {
            std::cerr << "Explicit package versions are not supported "
                        "in this integration step yet.\n";
            return 1;
        }

        const std::string packageName = packageInput;

        try {
            ManifestManager manifestManager("safepkg.json");

            // 1. Read existing direct dependencies.
            auto directDependencies =
                manifestManager.readDependencies();

            // 2. Add the requested package to the in-memory map.
            // The latest version will be fetched and resolved.
            directDependencies[packageName] = "*";

            // 3. Create metadata provider.
            HttpClient httpClient;

            DependencyResolver resolver;

            DependencyResolver::MetadataProvider fetchMetadata =
                [&httpClient](const std::string& name) {
                    std::string response = httpClient.get(
                        "https://registry.npmjs.org/" + name
                    );

                    if (response.empty()) {
                        throw std::runtime_error(
                            "Failed to fetch metadata for " + name
                        );
                    }

                    return nlohmann::json::parse(response);
                };

            // 4. Resolve the complete dependency graph.
            auto resolvedPackages =
                resolver.resolve(directDependencies, fetchMetadata);

            // 5. Install all resolved packages.
            PackageInstaller installer;

            if (!installer.installResolvedPackages(resolvedPackages)) {
                std::cerr << "Package installation failed.\n";
                return 1;
            }

            // 6. Update manifest only after successful installation.
            manifestManager.addDependency(
                packageName,
                resolvedPackages.at(packageName)
            );

            std::cout << "\nInstallation completed successfully!\n";
            return 0;
        }
        catch (const std::exception& e) {
            std::cerr << "Installation failed: "
                    << e.what() << '\n';
            return 1;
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
