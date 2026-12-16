
#pragma once

#include <cctype>
#include <stdexcept>
#include <string>

inline bool isSafePackageName(const std::string& name) {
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

// Supports "express", "express@4.21.2", "express@^4.0.0".
struct PackageSpec {
    std::string name;
    std::string requirement;
};

inline PackageSpec parsePackageSpec(const std::string& argument) {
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
