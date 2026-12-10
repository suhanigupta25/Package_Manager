#include "DependencyResolver.h"
#include "VersionResolver.h"
#include <iostream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int failures = 0;

static int test_num=0;

void check(bool condition, const char* name) {
    std::cout << (condition ? "PASS " : "FAIL ") << name << ++test_num << '\n';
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

    check(
    VersionResolver::resolveVersionForAllRequirements(
        list, {"*"}
    ) == "5.0.0",
    "wildcard selects highest available version"
);

check(
    VersionResolver::resolveVersionForAllRequirements(
        list, {"4.x"}
    ) == "4.21.2",
    "major wildcard"
);

check(
    VersionResolver::resolveVersionForAllRequirements(
        list, {"4.19.*"}
    ) == "4.19.0",
    "minor wildcard"
);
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


        std::vector<std::string> lodash{"3.10.1", "4.0.0", "4.2.0", "4.17.21", "5.0.0"};

    check(resolver.resolveWithRequirements("lodash", lodash,
              {{"A", "lodash", "^4.0.0"}}) == "4.17.21",
          "one requirement");
    check(resolver.resolveWithRequirements("lodash", lodash,
              {{"A", "lodash", "^4.0.0"}, {"B", "lodash", "<4.5.0"}}) == "4.2.0",
          "two requirements narrow the choice");

    auto messageFor = [&](std::vector<DependencyRequirement> reqs) {
        try { resolver.resolveWithRequirements("lodash", lodash, reqs); }
        catch (const std::runtime_error& e) { return std::string(e.what()); }
        return std::string();
    };

    std::string conflictText = messageFor(
        {{"A", "lodash", "^3.0.0"}, {"B", "lodash", "^4.0.0"}});
    check(conflictText.find("conflict detected: lodash") != std::string::npos &&
          conflictText.find("A: ^3.0.0") != std::string::npos &&
          conflictText.find("B: ^4.0.0") != std::string::npos,
          "conflict names both parents");

    std::string badText = messageFor({{"A", "lodash", "^4.0.0"}, {"B", "lodash", "latest"}});
    check(badText.find("Unsupported version range") != std::string::npos &&
          badText.find("B") != std::string::npos,
          "unreadable range names its parent");

    check(!messageFor({}).empty(), "no requirements is an error");
    
    // ---- collectRequirements, with a fake registry ----
    std::map<std::string, std::map<std::string, std::map<std::string, std::string>>> reg;
    auto fakeRegistry = [&reg](const std::string& name) {
        if (reg.count(name) == 0) throw std::runtime_error("HTTP error: 404");
        json data;
        for (const auto& v : reg[name]) {
            data["versions"][v.first]["dependencies"] = json(v.second);
        }
        return data;
    };

    reg = {{"a", {{"1.0.0", {{"b", "^1.0.0"}}}}},
           {"b", {{"1.0.0", {{"c", "1.0.0"}}}, {"1.2.0", {{"c", "1.0.0"}}}}},
           {"c", {{"1.0.0", {}}}}};
    {
        ResolverState state;
        auto found = resolver.collectRequirements({{"a", "^1.0.0"}}, fakeRegistry, state);
        check(found.size() == 3, "finds transitive packages");
        check(state.selected["b"] == "1.2.0", "chooses highest matching version");
        check(found["c"][0].parentPackage == "b@1.2.0", "records the parent");
    }

    reg = {{"a", {{"1.0.0", {{"c", "^1.0.0"}}}}},
           {"b", {{"1.0.0", {{"c", "<1.5.0"}}}}},
           {"c", {{"1.4.0", {}}, {"1.9.0", {}}}}};
    {
        ResolverState state;
        auto found = resolver.collectRequirements(
            {{"a", "1.0.0"}, {"b", "1.0.0"}}, fakeRegistry, state);
        check(found["c"].size() == 2, "collects both requirements for a shared package");
    }

    reg = {{"a", {{"1.0.0", {{"b", "1.0.0"}}}}}, {"b", {{"1.0.0", {{"a", "1.0.0"}}}}}};
    {
        ResolverState state;
        auto found = resolver.collectRequirements({{"a", "1.0.0"}}, fakeRegistry, state);
        check(found.size() == 2, "cycle terminates");
    }

    reg = {{"a", {{"1.0.0", {{"nope", "1.0.0"}}}}}};
    {
        ResolverState state;
        bool failed = false;
        try { resolver.collectRequirements({{"a", "1.0.0"}}, fakeRegistry, state); }
        catch (const std::runtime_error& e) {
            failed = std::string(e.what()).find("required by a@1.0.0") != std::string::npos;
        }
        check(failed, "missing package names its parent");
    }

    // ---- resolve: the full loop ----
    auto messageOf = [&](std::map<std::string, std::string> direct) {
        try { resolver.resolve(direct, fakeRegistry); }
        catch (const std::runtime_error& e) { return std::string(e.what()); }
        return std::string();
    };
    auto has = [](const std::string& text, const std::string& part) {
        return text.find(part) != std::string::npos;
    };

    reg = {{"a", {{"1.0.0", {{"c", "^1.0.0"}}}}},
           {"b", {{"1.0.0", {{"c", "<1.5.0"}}}}},
           {"c", {{"1.4.0", {}}, {"1.9.0", {{"extra", "1.0.0"}}}}},
           {"extra", {{"1.0.0", {}}}}};
    {
        auto plan = resolver.resolve({{"a", "1.0.0"}, {"b", "1.0.0"}}, fakeRegistry);
        check(plan["c"] == "1.4.0", "later requirement lowers an earlier choice");
        check(plan.count("extra") == 0, "dependencies of the replaced version are dropped");
    }

    reg = {{"a", {{"1.0.0", {{"b", "^1.0.0"}}}}},
           {"b", {{"1.0.0", {{"c", "1.0.0"}}}}}, {"c", {{"1.0.0", {}}}}};
    check(resolver.resolve({{"a", "^1.0.0"}}, fakeRegistry).size() == 3,
          "transitive plan");
    check(resolver.resolve({}, fakeRegistry).empty(), "empty project");

    reg = {{"a", {{"1.0.0", {{"c", "^1.0.0"}}}}},
           {"b", {{"1.0.0", {{"c", "^2.0.0"}}}}},
           {"c", {{"1.0.0", {}}, {"2.0.0", {}}}}};
    std::string conflictMsg = messageOf({{"a", "1.0.0"}, {"b", "1.0.0"}});
    check(has(conflictMsg, "conflict detected: c") &&
          has(conflictMsg, "a@1.0.0: ^1.0.0") && has(conflictMsg, "b@1.0.0: ^2.0.0"),
          "conflict names both parents");

    reg = {{"a", {{"1.0.0", {{"b", "1.0.0"}}}}}, {"b", {{"1.0.0", {{"a", "1.0.0"}}}}}};
    check(resolver.resolve({{"a", "1.0.0"}}, fakeRegistry).size() == 2, "cycle");

    reg = {{"a", {{"1.0.0", {{"b", "latest"}}}}}, {"b", {{"1.0.0", {}}}}};
    check(has(messageOf({{"a", "1.0.0"}}), "required by a@1.0.0"),
          "unreadable range names the parent");

    reg = {{"x", {{"1.0.0", {}}}}};
    check(has(messageOf({{"x", "^9.0.0"}}), "conflict detected: x"),
          "no matching version for a direct dependency");

    reg = {{"a", {{"1.0.0", {}}, {"2.0.0", {{"b", "1.0.0"}}}}},
           {"b", {{"1.0.0", {{"a", "<2.0.0"}}}}}};
    check(has(messageOf({{"a", ">=1.0.0"}}), "stable result"),
          "flip-flopping choices stop at the limit");


    std::vector<std::string> v{"0.9.0", "1.0.0", "1.2.0", "1.2.9",
                               "1.9.0", "2.1.2", "2.9.0", "3.0.0"};
    auto pick = [&](const std::string& r) {
        return VersionResolver::resolveVersion(v, r);
    };
    check(pick("1") == "1.9.0", "major only");
    check(pick("1.x") == "1.9.0", "x wildcard");
    check(pick("1.2") == "1.2.9", "major.minor");
    check(pick("*") == "3.0.0", "star");
    check(pick(">= 2.1.2 < 3") == "2.9.0", "compound with partial");
    check(pick("^1.2") == "1.9.0", "partial caret");
    check(pick("~1.2.0") == "1.2.9", "full tilde still works");

    return failures == 0 ? 0 : 1;
}