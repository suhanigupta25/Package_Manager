
#pragma once

#include <string>
#include <vector>

struct Version {
    int major;
    int minor;
    int patch;
};

class VersionResolver {
private:
    struct VersionRange {
        std::string operation;
        Version version;
    };

    static int parseComponent(const std::string& component);

    static VersionRange parseRange(
        const std::string& requirement
    );

    static std::vector<VersionRange> parseRanges(
        const std::string& requirement
    );

    static bool matchesRange(
        const Version& actual,
        const VersionRange& range
    );

public:
    static Version parseVersion(const std::string& version);

    static int compareVersions(
        const Version& v1,
        const Version& v2
    );

    static bool satisfiesRequirement(
        const Version& version,
        const std::string& requirement
    );

    static std::string resolveVersion(
        const std::vector<std::string>& availableVersions,
        const std::string& requirement
    );

    static std::string resolveVersionForAllRequirements(
        const std::vector<std::string>& availableVersions,
        const std::vector<std::string>& requirements
    );
};
