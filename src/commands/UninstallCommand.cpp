
#include "CommandHandlers.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

#include "commands/PackageSpec.h"
#include "DependencyResolver.h"
#include "lockfile/LockfileManager.h"

namespace fs = std::filesystem;

int runUninstallCommand(const ParsedCommand& command) {
    if (command.arguments.size() != 1) {
        std::cerr << "Usage: safepkg uninstall <package-name>\n";
        return 1;
    }

    const std::string packageName = command.arguments[0];

    if (!isSafePackageName(packageName)) {
        std::cerr << "Invalid package name.\n";
        return 1;
    }

    fs::path manifestPath = "safepkg.json";
    fs::path lockfilePath = "safepkg-lock.json";
    fs::path nodeModules = "node_modules";

    try {
        // 1. Read and validate manifest.
        if (!fs::exists(manifestPath)) {
            throw std::runtime_error("Project is not initialized.");
        }

        std::ifstream file(manifestPath);

        if (!file.is_open()) {
            throw std::runtime_error("Could not open safepkg.json.");
        }

        nlohmann::json manifest;
        file >> manifest;
        file.close();

        if (!manifest.contains("dependencies") ||
            !manifest["dependencies"].is_object() ||
            !manifest["dependencies"].contains(packageName)) {
            throw std::runtime_error(
                packageName + " is not a direct dependency."
            );
        }

        // 2. Prepare updated direct dependencies.
        auto directDependencies =
            manifest["dependencies"]
                .get<std::map<std::string, std::string>>();

        directDependencies.erase(packageName);

        // 3. Read and validate lockfile.
        std::set<std::string> packagesToRemove;

        if (fs::exists(lockfilePath)) {
            LockfileManager lockfileManager(lockfilePath);
            DependencyResolver resolver;

            auto lockedPackages = lockfileManager.readPackages();

            // Validate the current graph before modifying anything.
            resolver.validateLockedPackages(
                manifest["dependencies"].get<
                    std::map<std::string, std::string>
                >(),
                lockedPackages
            );

            // Find packages still required by remaining dependencies.
            auto reachable =
                DependencyResolver::getReachablePackages(
                    directDependencies,
                    lockedPackages
                );

            // Keep only reachable packages in the new lockfile.
            std::map<std::string, LockedPackage> updatedLockfile;

            for (const auto& [name, package] : lockedPackages) {
                if (reachable.count(name)) {
                    updatedLockfile[name] = package;
                } else {
                    packagesToRemove.insert(name);
                }
            }

            // Validate the resulting graph too.
            resolver.validateLockedPackages(
                directDependencies,
                updatedLockfile
            );

            // Stage the updated lockfile separately.
            LockfileManager stagedLockfileManager(
                "safepkg-lock.json.next"
            );

            stagedLockfileManager.writePackages(updatedLockfile);
        } else {
            // Without a lockfile, we cannot safely determine
            // which transitive packages are orphaned.
            packagesToRemove.insert(packageName);

            std::cout
                << "Warning: No lockfile found. "
                << "Only the requested package will be removed.\n";
        }

        // 4. Prepare updated manifest in a temporary file.
        manifest["dependencies"] = directDependencies;

        fs::path manifestTempPath = "safepkg.json.tmp";

        {
            std::ofstream tempFile(manifestTempPath);

            if (!tempFile.is_open()) {
                throw std::runtime_error(
                    "Could not create temporary manifest."
                );
            }

            tempFile << manifest.dump(2) << '\n';

            if (!tempFile) {
                throw std::runtime_error(
                    "Failed to write temporary manifest."
                );
            }
        }

        // 5. Commit manifest and lockfile with rollback support.
        fs::path manifestBackupPath = "safepkg.json.backup";
        fs::path stagedLockfilePath = "safepkg-lock.json.next";

        std::error_code error;

        bool hasLockfile = fs::exists(lockfilePath);

        // Preserve original manifest before replacing it.
        fs::copy_file(
            manifestPath,
            manifestBackupPath,
            fs::copy_options::overwrite_existing
        );

        // Commit updated manifest.
        fs::rename(manifestTempPath, manifestPath, error);

        if (error) {
            std::string manifestError = error.message();

            std::error_code cleanupError;
            fs::remove(manifestBackupPath, cleanupError);

            throw std::runtime_error(
                "Could not update manifest: " + manifestError
            );
        }

        // Commit updated lockfile.
        if (hasLockfile) {
            error.clear();

            fs::rename(
                stagedLockfilePath,
                lockfilePath,
                error
            );

            if (error) {
                std::string lockfileError = error.message();

                // Restore original manifest.
                std::error_code rollbackError;

                fs::rename(
                    manifestBackupPath,
                    manifestPath,
                    rollbackError
                );

                if (rollbackError) {
                    throw std::runtime_error(
                        "Lockfile update failed: " + lockfileError +
                        ". Manifest rollback also failed: " +
                        rollbackError.message()
                    );
                }

                throw std::runtime_error(
                    "Lockfile update failed. Original manifest restored: " +
                    lockfileError
                );
            }
        }

        // Both commits succeeded. Clean up the backup.
        std::error_code cleanupError;
        fs::remove(manifestBackupPath, cleanupError);

        if (cleanupError) {
            std::cerr
                << "Warning: Could not remove manifest backup: "
                << cleanupError.message() << '\n';
        }

        std::cout << "Manifest and lockfile updated successfully.\n";

        // 7. Remove packages no longer needed.
        for (const std::string& name : packagesToRemove) {
            fs::path packagePath = nodeModules / name;

            if (!fs::exists(packagePath)) {
                continue;
            }

            error.clear();
            fs::remove_all(packagePath, error);

            if (error) {
                std::cerr
                    << "Warning: Could not remove "
                    << name << ": " << error.message() << '\n';
            } else {
                std::cout << "Removed " << name << '\n';
            }
        }

        std::cout << "\nSuccessfully uninstalled "
                  << packageName << ".\n";
    }
    catch (const std::exception& e) {
        std::cerr << "Uninstallation failed: "
                  << e.what() << '\n';
        return 1;
    }

    return 0;
}
