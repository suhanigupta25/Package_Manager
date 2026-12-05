#pragma once

#include <string>
#include <map>
#include <filesystem>

class DependencyResolver {
public:
    std::map<std::string, std::string> readDependencies(
        const std::filesystem::path& packageJsonPath
    );
};