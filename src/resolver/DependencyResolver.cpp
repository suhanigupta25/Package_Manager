
#include "DependencyResolver.h"
#include "VersionResolver.h"

#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>
#include <deque>
#include <queue>
#include <set>

using json = nlohmann::json;
namespace {
const int MAX_PASSES = 100;
}

std::map<std::string, std::string>
DependencyResolver::readDependencies(
    const std::filesystem::path& packageJsonPath
) {
    std::ifstream file(packageJsonPath);

    if (!file.is_open()) {
        throw std::runtime_error("Could not open package.json");
    }

    json data = json::parse(file);

    if (!data.contains("dependencies")) {
        return {};
    }

    if (!data["dependencies"].is_object()) {
        throw std::runtime_error("Invalid dependencies field");
    }

    std::map<std::string, std::string> dependencies;

    for (auto it = data["dependencies"].begin();
         it != data["dependencies"].end(); ++it) {

        if (!it.value().is_string()) {
            throw std::runtime_error(
                "Invalid dependency version requirement"
            );
        }

        dependencies[it.key()] = it.value().get<std::string>();
    }

    return dependencies;
}

std::map<std::string, std::string>
DependencyResolver::readDependenciesFromMetadata(
    const json& packageMetadata,
    const std::string& version
) {
    if (!packageMetadata.contains("versions") ||
        !packageMetadata["versions"].is_object()) {
        throw std::runtime_error("Invalid npm package metadata");
    }

    const auto& versions = packageMetadata["versions"];

    if (!versions.contains(version)) {
        throw std::runtime_error(
            "Requested version not found in npm metadata: " + version
        );
    }

    const auto& versionData = versions[version];

    if (!versionData.is_object()) {
        throw std::runtime_error("Invalid version metadata");
    }

    if (!versionData.contains("dependencies")) {
        return {};
    }
    if (!versionData["dependencies"].is_object()) {
    throw std::runtime_error("Invalid dependencies field");
}
    std::map<std::string, std::string> dependencies;

        for (auto it = versionData["dependencies"].begin();
            it != versionData["dependencies"].end(); ++it) {

            if (!it.value().is_string()) {
                throw std::runtime_error(
                    "Invalid dependency version requirement"
                );
            }

            dependencies[it.key()] = it.value().get<std::string>();
        }

        return dependencies;



}

std::vector<std::string>
DependencyResolver::getAvailableVersions(const json& packageMetadata) {
    if (!packageMetadata.contains("versions") ||
        !packageMetadata["versions"].is_object()) {
        throw std::runtime_error("Invalid npm package metadata");
    }
    std::vector<std::string> available;
    for (const auto& item : packageMetadata["versions"].items()) {
        available.push_back(item.key());
    }
    return available;
}

std::string DependencyResolver::resolveDependencyVersion(
    const std::vector<std::string>& availableVersions,
    const std::string& requirement
) {
    return VersionResolver::resolveVersion(availableVersions, requirement);
}

std::map<std::string, std::string>
DependencyResolver::resolveDirectDependencies(
    const std::map<std::string, std::string>& directDependencies,
    const MetadataProvider& fetchMetadata
) {
    std::map<std::string, std::string> chosen;

    for (const auto& dependency : directDependencies) {
        const std::string& name = dependency.first;
        const std::string& requirement = dependency.second;

        json metadata = fetchMetadata(name);

        try {
            chosen[name] = resolveDependencyVersion(
                getAvailableVersions(metadata), requirement);
        }
        catch (const std::exception& e) {
            throw std::runtime_error(
                "Cannot resolve " + name + " \"" + requirement + "\": " +
                e.what());
        }
    }

    return chosen;
}


std::string DependencyResolver::resolveWithRequirements(
    const std::string& packageName,
    const std::vector<std::string>& availableVersions,
    const std::vector<DependencyRequirement>& requirements
) {
    if (requirements.empty()) {
        throw std::runtime_error("No requirements given for " + packageName);
    }

    std::vector<std::string> ranges;

    for (const auto& requirement : requirements) {
        try {
            VersionResolver::satisfiesRequirement(
                {0, 0, 0}, requirement.versionRange);
        }
        catch (const std::invalid_argument&) {
            throw std::runtime_error(
                "Unsupported version range \"" + requirement.versionRange +
                "\" for " + packageName + " (required by " +
                requirement.parentPackage + ")");
        }
        ranges.push_back(requirement.versionRange);
    }

    try {
        return VersionResolver::resolveVersionForAllRequirements(
            availableVersions, ranges);
    }
    catch (const std::runtime_error&) {
        std::string message =
            "Dependency conflict detected: " + packageName +
            "\n\nRequired by:\n";
        for (const auto& requirement : requirements) {
            message += "  " + requirement.parentPackage + ": " +
                       requirement.versionRange + "\n";
        }
        message += "\nNo common compatible version was found.\n"
                   "Installation aborted.";
        throw std::runtime_error(message);
    }
}


RequirementMap DependencyResolver::collectRequirements(
    const std::map<std::string, std::string>& directDependencies,
    const MetadataProvider& fetchMetadata,
    ResolverState& state
) {
    RequirementMap requirements;
    std::set<std::string> expanded;
    std::deque<DependencyRequirement> queue;

    for (const auto& direct : directDependencies) {
        queue.push_back({"your project", direct.first, direct.second});
    }

    while (!queue.empty()) {
        DependencyRequirement request = queue.front();
        queue.pop_front();

        const std::string& name = request.packageName;

        if (state.metadata.count(name) == 0) {
            try {
                state.metadata[name] = fetchMetadata(name);
            }
            catch (const std::exception& e) {
                throw std::runtime_error(
                    "Could not fetch " + name + " (required by " +
                    request.parentPackage + "): " + e.what());
            }
        }

        requirements[name].push_back(request);

        if (!expanded.insert(name).second) {
            continue;
        }

        if (state.selected.count(name) == 0) {
            try {
                state.selected[name] = resolveDependencyVersion(
                    getAvailableVersions(state.metadata[name]),
                    request.versionRange);
            }
            catch (const std::exception&) {
                continue;
            }
        }

        const std::string& version = state.selected[name];

        for (const auto& child : readDependenciesFromMetadata(
                 state.metadata[name], version)) {
            queue.push_back({name + "@" + version, child.first, child.second});
        }
    }

    return requirements;
}


std::map<std::string, std::string> DependencyResolver::resolve(
    const std::map<std::string, std::string>& directDependencies,
    const MetadataProvider& fetchMetadata
) {
    ResolverState state;

    for (int pass = 0; pass < MAX_PASSES; ++pass) {
        RequirementMap requirements = collectRequirements(
            directDependencies, fetchMetadata, state);

        bool changed = false;

        for (const auto& entry : requirements) {
            const std::string& name = entry.first;

            std::string best = resolveWithRequirements(
                name, getAvailableVersions(state.metadata[name]),
                entry.second);

            if (state.selected[name] != best) {
                state.selected[name] = best;
                changed = true;
            }
        }

        if (changed) {
            continue;
        }

        std::map<std::string, std::string> result;

        for (const auto& entry : requirements) {
            result[entry.first] = state.selected[entry.first];
        }

        return result;
    }

    throw std::runtime_error(
        "Dependency resolution did not reach a stable result.");
}


void DependencyResolver::validateLockedPackages(
    const std::map<std::string, std::string>& directDependencies,
    const std::map<std::string, LockedPackage>& lockedPackages
) {
    std::set<std::string> expanded;
    // Each queued item needs package name + required range.
    std::queue<std::pair<std::string, std::string>> requirements;

    for (const auto& dependency : directDependencies) {
        requirements.push({
            dependency.first,
            dependency.second
        });
    }

    while (!requirements.empty()) {
        auto current = requirements.front();
        requirements.pop();

        const std::string& packageName = current.first;
        const std::string& requiredRange = current.second;

        auto locked = lockedPackages.find(packageName);

        if (locked == lockedPackages.end()) {
            throw std::runtime_error(
                "Lockfile is missing package: " + packageName
            );
        }

        const std::string& selectedVersion = locked->second.version;

        // Check whether the locked version satisfies the requirement.
        try {
            Version parsedVersion =
                VersionResolver::parseVersion(selectedVersion);

            if (!VersionResolver::satisfiesRequirement(
                    parsedVersion, requiredRange)) {

                throw std::runtime_error(
                    "Locked version conflict for " + packageName +
                    ": selected " + selectedVersion +
                    ", required " + requiredRange
                );
            }
        }
        catch (const std::runtime_error&) {
            throw;
        }
        catch (const std::exception& e) {
            throw std::runtime_error(
                "Invalid locked version or requirement for " +
                packageName + ": " + e.what()
            );
        }

        // Expand each package only once to prevent infinite cycles.
        if (!expanded.insert(packageName).second) {
            continue;
        }

        // Visit this package's transitive dependencies.
        for (const auto& dependency : locked->second.dependencies) {
            requirements.push({
                dependency.first,
                dependency.second
            });
        }
    }

    // Every package in the lockfile must be reachable.
    for (const auto& package : lockedPackages) {
        if (expanded.count(package.first) == 0) {
            throw std::runtime_error(
                "Lockfile contains an unreachable package: " +
                package.first
            );
        }
    }
}

std::set<std::string> DependencyResolver::getReachablePackages(
    const std::map<std::string, std::string>& directDependencies,
    const std::map<std::string, LockedPackage>& lockedPackages
) {
    std::set<std::string> reachable;
    std::queue<std::string> pending;

    // Start traversal from direct dependencies.
    for (const auto& [packageName, versionRange] : directDependencies) {
        pending.push(packageName);
    }

    while (!pending.empty()) {
        std::string packageName = pending.front();
        pending.pop();

        // Already processed.
        if (reachable.count(packageName)) {
            continue;
        }

        auto it = lockedPackages.find(packageName);

        if (it == lockedPackages.end()) {
            throw std::runtime_error(
                "Package missing from lockfile: " + packageName
            );
        }

        reachable.insert(packageName);

        // Traverse its transitive dependencies.
        for (const auto& [dependencyName, versionRange]
             : it->second.dependencies) {

            pending.push(dependencyName);
        }
    }

    return reachable;
}