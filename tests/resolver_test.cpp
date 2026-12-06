#include "DependencyResolver.h"
#include "VersionResolver.h"
#include <iostream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int failures = 0;

void check(bool condition, const char* name) {
    std::cout << (condition ? "PASS " : "FAIL ") << name << '\n';
    if (!condition) ++failures;
}

bool throwsError(const json& metadata, const std::string& version) {
    try {
        DependencyResolver().readDependenciesFromMetadata(metadata, version);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

int main() {
    json metadata = json::parse(R"({
        "versions": {
            "1.0.0": { "dependencies": { "a": "^1.0.0" } },
            "2.0.0": { "dependencies": { "b": "~2.1.0", "c": "3.0.0" } },
            "3.0.0": {},
            "4.0.0": { "dependencies": [] },
            "5.0.0": { "dependencies": { "a": 5 } },
            "6.0.0": "broken"
        }
    })");

    DependencyResolver resolver;

    auto one = resolver.readDependenciesFromMetadata(metadata, "1.0.0");
    check(one.size() == 1 && one["a"] == "^1.0.0", "reads one dependency");

    auto two = resolver.readDependenciesFromMetadata(metadata, "2.0.0");
    check(two.size() == 2 && two.count("a") == 0, "uses the selected version only");

    check(resolver.readDependenciesFromMetadata(metadata, "3.0.0").empty(),
          "no dependencies field gives empty map");

    check(throwsError(metadata, "9.9.9"), "unknown version");
    check(throwsError(metadata, "4.0.0"), "dependencies is not an object");
    check(throwsError(metadata, "5.0.0"), "requirement is not a string");
    check(throwsError(metadata, "6.0.0"), "version entry is not an object");
    check(throwsError(json::object(), "1.0.0"), "missing versions field");

        auto available = resolver.getAvailableVersions(metadata);
    check(available.size() == 6, "lists all version keys");

    std::vector<std::string> list{"4.18.0", "4.19.0", "4.21.2", "5.0.0"};
    check(resolver.resolveDependencyVersion(list, "^4.0.0") == "4.21.2",
          "caret picks highest 4.x");
    check(resolver.resolveDependencyVersion(list, "~4.18.0") == "4.18.0",
          "tilde stays on 4.18");
    check(VersionResolver::resolveVersionForAllRequirements(
              list, {"^4.0.0", "^4.19.0"}) == "4.21.2",
          "compatible requirements");

    bool conflict = false;
    try {
        VersionResolver::resolveVersionForAllRequirements(
            list, {"^4.0.0", "^5.0.0"});
    } catch (const std::runtime_error&) {
        conflict = true;
    }
    check(conflict, "incompatible requirements");

        auto fake = [](const std::string& name) {
        if (name == "missing") throw std::runtime_error("HTTP error: 404");
        return json::parse(R"({"versions": {
            "1.0.0": {}, "1.5.0": {}, "2.0.0": {}, "2.1.0-beta.1": {}}})");
    };
    auto direct = resolver.resolveDirectDependencies(
        {{"x", "^1.0.0"}, {"y", "~2.0.0"}}, fake);
    check(direct["x"] == "1.5.0" && direct["y"] == "2.0.0",
          "resolves direct dependencies");

    bool noMatch = false;
    try { resolver.resolveDirectDependencies({{"x", "^9.0.0"}}, fake); }
    catch (const std::runtime_error&) { noMatch = true; }
    check(noMatch, "direct dependency with no matching version");

    bool badFetch = false;
    try { resolver.resolveDirectDependencies({{"missing", "1.0.0"}}, fake); }
    catch (const std::runtime_error&) { badFetch = true; }
    check(badFetch, "direct dependency fetch failure");
    
    return failures == 0 ? 0 : 1;
}