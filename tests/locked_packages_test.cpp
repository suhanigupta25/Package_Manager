
#include "../src/resolver/DependencyResolver.h"

#include <iostream>
#include <stdexcept>
#include <map>
#include <string>

int passed = 0;
int failed = 0;

void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "PASS " << name << '\n';
        passed++;
    } else {
        std::cout << "FAIL " << name << '\n';
        failed++;
    }
}

template <typename Function>
bool throwsException(Function function) {
    try {
        function();
        return false;
    } catch (const std::exception&) {
        return true;
    }
}

int main() {
    DependencyResolver resolver;

    using PackageMap = std::map<std::string, LockedPackage>;
    using DependencyMap = std::map<std::string, std::string>;

    // Test 1: Valid direct dependency
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked = {
            {"express", {"5.3.0", {}}}
        };

        check(
            !throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "valid direct dependency"
        );
    }

    // Test 2: Valid transitive dependency
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked = {
            {"express", {
                "5.3.0",
                {{"accepts", "^2.0.0"}}
            }},
            {"accepts", {"2.0.0", {}}}
        };

        check(
            !throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "valid transitive dependency"
        );
    }

    // Test 3: Missing direct dependency
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked;

        check(
            throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "missing direct package"
        );
    }

    // Test 4: Missing transitive dependency
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked = {
            {"express", {
                "5.3.0",
                {{"accepts", "^2.0.0"}}
            }}
        };

        check(
            throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "missing transitive package"
        );
    }

    // Test 5: Direct version violates manifest requirement
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked = {
            {"express", {"4.21.2", {}}}
        };

        check(
            throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "direct version violates manifest range"
        );
    }

    // Test 6: Transitive version violates parent's requirement
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked = {
            {"express", {
                "5.3.0",
                {{"accepts", "^2.0.0"}}
            }},
            {"accepts", {"1.0.0", {}}}
        };

        check(
            throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "transitive version violates parent range"
        );
    }

    // Test 7: Unreachable package
    {
        DependencyMap direct = {
            {"express", "^5.0.0"}
        };

        PackageMap locked = {
            {"express", {"5.3.0", {}}},
            {"unused-package", {"1.0.0", {}}}
        };

        check(
            throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "rejects unreachable package"
        );
    }

    // Test 8: Cyclic dependencies
    {
        DependencyMap direct = {
            {"package-a", "^1.0.0"}
        };

        PackageMap locked = {
            {"package-a", {
                "1.0.0",
                {{"package-b", "^1.0.0"}}
            }},
            {"package-b", {
                "1.0.0",
                {{"package-a", "^1.0.0"}}
            }}
        };

        check(
            !throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "handles cyclic dependencies"
        );
    }

    // Test 9: Same package required by multiple parents
    {
        DependencyMap direct = {
            {"package-a", "^1.0.0"},
            {"package-b", "^1.0.0"}
        };

        PackageMap locked = {
            {"package-a", {
                "1.0.0",
                {{"shared", "^1.0.0"}}
            }},
            {"package-b", {
                "1.0.0",
                {{"shared", "~1.2.0"}}
            }},
            {"shared", {"1.2.3", {}}}
        };

        check(
            !throwsException([&]() {
                resolver.validateLockedPackages(direct, locked);
            }),
            "checks requirements from multiple parents"
        );
    }

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}
