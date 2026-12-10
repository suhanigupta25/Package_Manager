
#include "../src/resolver/DependencyResolver.h"
#include <iostream>
#include <stdexcept>
#include <map>
#include <set>

using namespace std;

void expect(
    const string& testName,
    const set<string>& actual,
    const set<string>& expected
) {
    if (actual == expected) {
        cout << "PASS " << testName << '\n';
    } else {
        cout << "FAIL " << testName << '\n';
    }
}

void expectThrows(
    const string& testName,
    const map<string, string>& direct,
    const map<string, LockedPackage>& locked
) {
    try {
        DependencyResolver::getReachablePackages(direct, locked);
        cout << "FAIL " << testName << '\n';
    } catch (const runtime_error&) {
        cout << "PASS " << testName << '\n';
    }
}

int main() {
    // Test 1: One direct dependency.
    {
        map<string, string> direct = {
            {"A", "^1.0.0"}
        };

        map<string, LockedPackage> locked = {
            {"A", {"1.0.0", {}}}
        };

        expect(
            "one direct dependency",
            DependencyResolver::getReachablePackages(direct, locked),
            {"A"}
        );
    }

    // Test 2: Transitive dependency.
    {
        map<string, string> direct = {
            {"A", "^1.0.0"}
        };

        map<string, LockedPackage> locked = {
            {"A", {"1.0.0", {{"B", "^1.0.0"}}}},
            {"B", {"1.0.0", {{"C", "^1.0.0"}}}},
            {"C", {"1.0.0", {}}}
        };

        expect(
            "transitive dependencies",
            DependencyResolver::getReachablePackages(direct, locked),
            {"A", "B", "C"}
        );
    }

    // Test 3: Shared dependency must remain reachable.
    {
        map<string, string> direct = {
            {"A", "^1.0.0"},
            {"B", "^1.0.0"}
        };

        map<string, LockedPackage> locked = {
            {"A", {"1.0.0", {{"C", "^1.0.0"}}}},
            {"B", {"1.0.0", {{"C", "^1.0.0"}}}},
            {"C", {"1.0.0", {}}}
        };

        // Simulate uninstalling A.
        direct.erase("A");

        expect(
            "shared dependency retained after uninstall",
            DependencyResolver::getReachablePackages(direct, locked),
            {"B", "C"}
        );
    }

    // Test 4: Orphaned dependency must not be reachable.
    {
        map<string, string> direct = {
            {"B", "^1.0.0"}
        };

        map<string, LockedPackage> locked = {
            {"A", {"1.0.0", {{"X", "^1.0.0"}}}},
            {"B", {"1.0.0", {{"C", "^1.0.0"}}}},
            {"C", {"1.0.0", {}}},
            {"X", {"1.0.0", {}}}
        };

        expect(
            "orphaned package excluded",
            DependencyResolver::getReachablePackages(direct, locked),
            {"B", "C"}
        );
    }

    // Test 5: Cyclic dependency.
    {
        map<string, string> direct = {
            {"A", "^1.0.0"}
        };

        map<string, LockedPackage> locked = {
            {"A", {"1.0.0", {{"B", "^1.0.0"}}}},
            {"B", {"1.0.0", {{"A", "^1.0.0"}}}}
        };

        expect(
            "cyclic dependencies",
            DependencyResolver::getReachablePackages(direct, locked),
            {"A", "B"}
        );
    }

    // Test 6: Missing transitive dependency.
    {
        map<string, string> direct = {
            {"A", "^1.0.0"}
        };

        map<string, LockedPackage> locked = {
            {"A", {"1.0.0", {{"B", "^1.0.0"}}}}
        };

        expectThrows(
            "missing transitive package",
            direct,
            locked
        );
    }

    cout << "Reachability tests completed.\n";
    return 0;
}
