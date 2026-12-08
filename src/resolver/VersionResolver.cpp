
#include "VersionResolver.h"
#include <sstream>
#include <stdexcept>
#include <charconv>
#include <system_error>

// 1. Convert a string component into an integer.
int VersionResolver::parseComponent(
    const std::string& component
) {
    if (component.empty()) {
        throw std::invalid_argument("Empty version component");
    }

    if (component.size() > 1 && component[0] == '0') {
        throw std::invalid_argument("Leading zero in version");
    }

    size_t pos = 0;
    int value = std::stoi(component, &pos);

    if (pos != component.size() || value < 0) {
        throw std::invalid_argument("Invalid version component");
    }

    return value;
}


// 2. Parse an actual version like "4.2.0".
Version VersionResolver::parseVersion(
    const std::string& version
) {
    size_t firstDot = version.find('.');
    size_t secondDot = version.find(
        '.',
        firstDot == std::string::npos ? 0 : firstDot + 1
    );

    if (firstDot == std::string::npos ||
        secondDot == std::string::npos ||
        version.find('.', secondDot + 1) != std::string::npos) {
        throw std::invalid_argument(
            "Version must have major.minor.patch format"
        );
    }

    return {
        parseComponent(version.substr(0, firstDot)),
        parseComponent(
            version.substr(firstDot + 1, secondDot - firstDot - 1)
        ),
        parseComponent(version.substr(secondDot + 1))
    };
}


// 3. Compare two actual versions.
int VersionResolver::compareVersions(
    const Version& v1,
    const Version& v2
) {
    if (v1.major != v2.major) {
        return v1.major > v2.major ? 1 : -1;
    }

    if (v1.minor != v2.minor) {
        return v1.minor > v2.minor ? 1 : -1;
    }

    if (v1.patch != v2.patch) {
        return v1.patch > v2.patch ? 1 : -1;
    }

    return 0;
}


// 4. Parse a requirement like "^4.2.0".
VersionResolver::VersionRange VersionResolver::parseRange(
    const std::string& requirement
) {
    if (requirement.empty()) {
        throw std::invalid_argument("Requirement is empty");
    }

    std::string operation;
    std::string versionPart;

    if (requirement.substr(0, 2) == ">=" ||
        requirement.substr(0, 2) == "<=") {
        operation = requirement.substr(0, 2);
        versionPart = requirement.substr(2);
    }
    else if (requirement[0] == '^' ||
             requirement[0] == '~' ||
             requirement[0] == '>' ||
             requirement[0] == '<') {
        operation = requirement.substr(0, 1);
        versionPart = requirement.substr(1);
    }
    else {
        operation = "=";
        versionPart = requirement;
    }

    return {operation, parseVersion(versionPart)};
}


// 5. Check whether an actual version matches a parsed range.
bool VersionResolver::matchesRange(
    const Version& actual,
    const VersionRange& range
) {
    int comparison = compareVersions(actual, range.version);

    if (range.operation == "=") return comparison == 0;
    if (range.operation == ">") return comparison > 0;
    if (range.operation == "<") return comparison < 0;
    if (range.operation == ">=") return comparison >= 0;
    if (range.operation == "<=") return comparison <= 0;

    if (range.operation == "^") {
        if (comparison < 0) return false;

        Version upperBound;

        if (range.version.major > 0) {
            upperBound = {range.version.major + 1, 0, 0};
        }
        else if (range.version.minor > 0) {
            upperBound = {0, range.version.minor + 1, 0};
        }
        else {
            upperBound = {0, 0, range.version.patch + 1};
        }

        return compareVersions(actual, upperBound) < 0;
    }

    if (range.operation == "~") {
        Version upperBound = {
            range.version.major,
            range.version.minor + 1,
            0
        };

        return comparison >= 0 &&
               compareVersions(actual, upperBound) < 0;
    }

    throw std::invalid_argument("Unsupported version operator");
}


// 6. Check one requirement.
bool VersionResolver::satisfiesRequirement(
    const Version& version,
    const std::string& requirement
) {
    for (const auto& range : parseRanges(requirement)) {
        if (!matchesRange(version, range)) {
            return false;
        }
    }

    return true;
}


// 7. Find the highest version satisfying one requirement.
std::string VersionResolver::resolveVersion(
    const std::vector<std::string>& availableVersions,
    const std::string& requirement
) {
    return resolveVersionForAllRequirements(availableVersions, {requirement});
}

// 8. Find the highest version satisfying ALL requirements.
std::string VersionResolver::resolveVersionForAllRequirements(
    const std::vector<std::string>& availableVersions,
    const std::vector<std::string>& requirements
) {
    if (requirements.empty()) {
        throw std::invalid_argument("No version requirements provided");
    }

    // Parse requirements once instead of repeatedly parsing them.
    std::vector<VersionRange> ranges;

    for (const auto& requirement : requirements) {
        std::vector<VersionRange> parsed = parseRanges(requirement);
        ranges.insert(ranges.end(), parsed.begin(), parsed.end());
    }

    std::string bestVersion;
    Version bestParsedVersion{0, 0, 0};

    for (const auto& version : availableVersions) {
        Version parsedVersion;

        try {
            parsedVersion = parseVersion(version);
        }
        catch (const std::invalid_argument&) {
            continue;
        }

        bool satisfiesAll = true;

        for (const auto& range : ranges) {
            if (!matchesRange(parsedVersion, range)) {
                satisfiesAll = false;
                break;
            }
        }

        if (!satisfiesAll) {
            continue;
        }

        if (bestVersion.empty() ||
            compareVersions(parsedVersion, bestParsedVersion) > 0) {
            bestVersion = version;
            bestParsedVersion = parsedVersion;
        }
    }

    if (bestVersion.empty()) {
        throw std::runtime_error(
            "No compatible version satisfies all requirements"
        );
    }

    return bestVersion;
}


std::vector<VersionResolver::VersionRange> VersionResolver::parseRanges(
    const std::string& requirement
) {
    std::istringstream input(requirement);
    std::vector<VersionRange> ranges;
    std::string token;

    while (input >> token) {
        size_t start = token.find_first_not_of("<>=^~");

        // Operator written separately, as in ">= 2.1.2".
        if (start == std::string::npos) {
            std::string next;
            if (!(input >> next)) {
                throw std::invalid_argument("Operator without a version");
            }
            start = token.size();
            token += next;
        }

        std::string op = token.substr(0, start);
        if (op == "=") op = "";

        if (op != "" && op != "^" && op != "~" && op != ">" &&
            op != "<" && op != ">=" && op != "<=") {
            throw std::invalid_argument("Unsupported operator: " + op);
        }

        // Read numbers until the end or a wildcard (x, X, *).
        std::istringstream versionText(token.substr(start));
        std::vector<int> numbers;
        std::string part;
        bool wildcard = false;
        int parts = 0;

        while (std::getline(versionText, part, '.')) {
            ++parts;
            if (part == "x" || part == "X" || part == "*") {
                wildcard = true;
            }
            else if (!wildcard) {
                numbers.push_back(parseComponent(part));
            }
            else {
                throw std::invalid_argument("Number after wildcard");
            }
        }

        if (parts == 0 || parts > 3 || token.back() == '.') {
            throw std::invalid_argument("Invalid version: " + token);
        }

        // Full version like 4.2.0: your existing parseRange handles it.
        if (numbers.size() == 3) {
            ranges.push_back(parseRange(op + token.substr(start)));
            continue;
        }

        // "*" or "x": any version.
        if (numbers.empty()) {
            if (op == ">" || op == "<") {
                throw std::invalid_argument("Invalid range: " + token);
            }
            ranges.push_back({">=", {0, 0, 0}});
            continue;
        }

        // Partial version such as "6" or "6.1".
        bool onlyMajor = numbers.size() == 1;
        Version lower{numbers[0], onlyMajor ? 0 : numbers[1], 0};
        Version nextMajor{lower.major + 1, 0, 0};
        Version upper = onlyMajor
            ? nextMajor
            : Version{lower.major, lower.minor + 1, 0};

        if (op == ">=") ranges.push_back({">=", lower});
        else if (op == "<") ranges.push_back({"<", lower});
        else if (op == ">") ranges.push_back({">=", upper});
        else if (op == "<=") ranges.push_back({"<", upper});
        else {
            if (op == "^" && lower.major > 0) upper = nextMajor;
            ranges.push_back({">=", lower});
            ranges.push_back({"<", upper});
        }
    }

    // An empty requirement means any version.
    if (ranges.empty()) {
        ranges.push_back({">=", {0, 0, 0}});
    }

    return ranges;
}