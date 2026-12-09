#include "InstalledPackages.h"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

std::vector<InstalledPackage> readInstalledPackages(
    const fs::path& nodeModules
) {
    std::vector<InstalledPackage> packages;

    if (!fs::exists(nodeModules) || !fs::is_directory(nodeModules)) {
        return packages;
    }

    for (const auto& entry : fs::directory_iterator(nodeModules)) {
        fs::path file = entry.path() / "package.json";

        if (!entry.is_directory() || !fs::exists(file)) {
            continue;
        }

        try {
            std::ifstream input(file);
            nlohmann::json data = nlohmann::json::parse(input);

            if (data.contains("name") && data["name"].is_string() &&
                data.contains("version") && data["version"].is_string()) {
                packages.push_back({
                    data["name"].get<std::string>(),
                    data["version"].get<std::string>()
                });
            }
        }
        catch (const std::exception&) {
            // A damaged package.json is skipped, as `list` does.
        }
    }

    std::sort(packages.begin(), packages.end(),
              [](const InstalledPackage& a, const InstalledPackage& b) {
                  return a.name < b.name;
              });

    return packages;
}