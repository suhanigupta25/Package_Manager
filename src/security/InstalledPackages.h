#pragma once

#include "OsvClient.h"

#include <filesystem>
#include <vector>

// Reads name and version from node_modules/<package>/package.json.
std::vector<InstalledPackage> readInstalledPackages(
    const std::filesystem::path& nodeModules
);