
#include "../src/lockfile/LockfileManager.h"

#include <iostream>
#include <filesystem>
#include <fstream>
#include <stdexcept>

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
    namespace fs = std::filesystem;

    const fs::path testDir = "lockfile_test_data";
    fs::remove_all(testDir);
    fs::create_directories(testDir);

    const fs::path lockPath = testDir / "safepkg-lock.json";

    LockfileManager manager(lockPath);

    // 1. Missing lockfile
    check(
        manager.readPackages().empty(),
        "missing lockfile returns empty map"
    );

    // 2. Write packages
    std::map<std::string, LockedPackage> packages;

    const std::string testIntegrity =
    "sha512-" + std::string(86, 'A') + "==";

    packages["express"] = {
        "5.3.0",
        {
            {"accepts", "^2.0.0"},
            {"body-parser", "^2.2.0"}
        },
        testIntegrity
    };

    packages["accepts"] = {
        "2.0.0",
        {},
        testIntegrity
    };

    manager.writePackages(packages);

    check(
        fs::exists(lockPath),
        "lockfile gets created"
    );

    // 3. Read back and verify
    auto loaded = manager.readPackages();

    check(
        loaded.size() == 2,
        "reads all locked packages"
    );

    check(
        loaded.at("express").version == "5.3.0",
        "preserves exact package version"
    );

    check(
        loaded.at("express").dependencies.at("accepts") == "^2.0.0",
        "preserves dependency range"
    );

    check(
        loaded.at("accepts").dependencies.empty(),
        "supports package with no dependencies"
    );

    
    // 4. Unsupported lockfile version
    {
        std::ofstream file(lockPath);
        file << R"({
            "lockfileVersion": 999,
            "packages": {}
        })";
    }

    check(
        throwsException([&]() {
            manager.readPackages();
        }),
        "rejects unsupported lockfile version"
    );

    // 5. Invalid package entry
    {
        std::ofstream file(lockPath);
        file << R"({
            "lockfileVersion": 2,
            "packages": {
                "express": {
                    "version": "5.3.0",
                    "dependencies": {}
                }
            }
        })";
    }

    check(
        throwsException([&]() {
            manager.readPackages();
        }),
        "rejects invalid package entry"
    );


    // 6. Invalid package entry
    {
        std::ofstream file(lockPath);
        file << R"({
            "lockfileVersion": 2,
            "packages": {
                "express": {
                    "version": 5
                }
            }
        })";
    }

    check(
        throwsException([&]() {
            manager.readPackages();
        }),
        "rejects invalid package entry"
    );

    fs::remove_all(testDir);

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}
