#pragma once

#include <string>
#include <map>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <vector>
#include <set>
#include "lockfile/LockfileManager.h"

struct DependencyRequirement {
    std::string parentPackage;
    std::string packageName;
    std::string versionRange;
};

struct ResolverState {
    std::map<std::string, nlohmann::json> metadata;
    std::map<std::string, std::string> selected;
};

using RequirementMap =
    std::map<std::string, std::vector<DependencyRequirement>>;

class DependencyResolver {
public:
    std::map<std::string, std::string> readDependencies(
        const std::filesystem::path& packageJsonPath
    );
    std::map<std::string, std::string> readDependenciesFromMetadata(
    const nlohmann::json& packageMetadata,
    const std::string& version
    );

    std::vector<std::string> getAvailableVersions(
    const nlohmann::json& packageMetadata);

    std::string resolveDependencyVersion(
        const std::vector<std::string>& availableVersions,
        const std::string& requirement);

    using MetadataProvider =
    std::function<nlohmann::json(const std::string&)>;

    std::map<std::string, std::string> resolveDirectDependencies(
        const std::map<std::string, std::string>& directDependencies,
        const MetadataProvider& fetchMetadata);

    std::string resolveWithRequirements(
    const std::string& packageName,
    const std::vector<std::string>& availableVersions,
    const std::vector<DependencyRequirement>& requirements);
    

    RequirementMap collectRequirements(
    const std::map<std::string, std::string>& directDependencies,
    const MetadataProvider& fetchMetadata,
    ResolverState& state);

    std::map<std::string, std::string> resolve(
    const std::map<std::string, std::string>& directDependencies,
    const MetadataProvider& fetchMetadata);

    void validateLockedPackages(
    const std::map<std::string, std::string>& directDependencies,
    const std::map<std::string, LockedPackage>& lockedPackages
    );

    static std::set<std::string> getReachablePackages(
    const std::map<std::string, std::string>& directDependencies,
    const std::map<std::string, LockedPackage>& lockedPackages
);
};