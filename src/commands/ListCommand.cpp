#include "CommandHandlers.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

int runListCommand(const ParsedCommand& command) {
    if (!command.arguments.empty()) {
        std::cerr << "Usage: safepkg list\n";
        return 1;
    }

    const std::filesystem::path nodeModules = "node_modules";

    if (!std::filesystem::exists(nodeModules) ||
        !std::filesystem::is_directory(nodeModules)) {
        std::cout << "No packages installed.\n";
        return 0;
    }

    std::vector<std::pair<std::string, std::string>> packages;

    for (const auto& entry :
         std::filesystem::directory_iterator(nodeModules)) {

        if (!entry.is_directory()) {
            continue;
        }

        const auto packageJsonPath =
            entry.path() / "package.json";

        if (!std::filesystem::exists(packageJsonPath)) {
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

                packages.emplace_back(
                    packageData["name"].get<std::string>(),
                    packageData["version"].get<std::string>()
                );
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

    std::cout << "\nTotal: " << packages.size()
              << " packages\n";

    return 0;
}