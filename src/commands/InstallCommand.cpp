
#include "CommandHandlers.h"

#include <exception>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ArchiveExtractor.h"
#include "DependencyResolver.h"
#include "HttpClient.h"
#include "commands/PackageSpec.h"
#include "installer/InstallTransaction.h"
#include "installer/PackageInstaller.h"
#include "lockfile/LockfileManager.h"
#include "manifest/ManifestManager.h"
#include "utils/FileSnapshot.h"
#include "utils/RegistryUrl.h"

namespace fs = std::filesystem;

int runInstallCommand(const ParsedCommand& command) {
    try {
        ManifestManager manifestManager("safepkg.json");
        LockfileManager lockfileManager("safepkg-lock.json");

        DependencyResolver resolver;
        HttpClient httpClient;
        ArchiveExtractor archiveExtractor;
        PackageInstaller installer(httpClient, archiveExtractor);

        // Read current project requirements.
        auto directDependencies = manifestManager.readDependencies();

        // CASE 1: No arguments + existing lockfile.
        // Install exactly what the lockfile specifies.
        if (command.arguments.empty() &&
            fs::exists("safepkg-lock.json")) {

            std::cout << "Reading lockfile...\n";

            auto lockedPackages = lockfileManager.readPackages();

            resolver.validateLockedPackages(
                directDependencies,
                lockedPackages
            );

            std::map<std::string, std::string> lockedVersions;
            std::map<std::string, std::string> lockedIntegrities;

            for (const auto& package : lockedPackages) {
                lockedVersions[package.first] =
                    package.second.version;

                lockedIntegrities[package.first] =
                    package.second.integrity;
            }

            std::cout << "Lockfile validated successfully.\n";
            std::cout << "Installing locked versions...\n";

            if (!installer.installResolvedPackages(
                    lockedVersions, lockedIntegrities)) {
                throw std::runtime_error(
                    "Installation of locked packages failed."
                );
            }

            std::cout << "\nInstallation completed successfully!\n";
            return 0;
        }

        // CASE 2: Explicit package arguments OR no lockfile.
        // Resolve a fresh dependency graph.
        std::vector<std::string> requestedNames;

        for (const std::string& argument : command.arguments) {
            PackageSpec spec = parsePackageSpec(argument);

            directDependencies[spec.name] = spec.requirement;
            requestedNames.push_back(spec.name);
        }

        // Cache metadata so we don't fetch it again while
        // constructing the lockfile.
        std::map<std::string, nlohmann::json> metadataCache;

        DependencyResolver::MetadataProvider fetchMetadata =
            [&httpClient, &metadataCache](const std::string& name) {
                auto cached = metadataCache.find(name);

                if (cached != metadataCache.end()) {
                    return cached->second;
                }

                std::string response =
                    httpClient.get(registryBaseUrl() + "/" + name);

                if (response.empty()) {
                    throw std::runtime_error(
                        "Failed to fetch metadata for " + name
                    );
                }

                nlohmann::json metadata =
                    nlohmann::json::parse(response);

                metadataCache[name] = metadata;

                return metadata;
            };

        std::cout << "Resolving dependencies...\n";

        auto resolvedPackages =
            resolver.resolve(directDependencies, fetchMetadata);

        // Construct the complete lockfile from the exact
        // versions selected by the resolver.
        std::map<std::string, LockedPackage> newLockfile;

        for (const auto& package : resolvedPackages) {
            const std::string& name = package.first;
            const std::string& version = package.second;

            LockedPackage lockedPackage;

            lockedPackage.version = version;

            lockedPackage.dependencies =
                resolver.readDependenciesFromMetadata(
                    metadataCache.at(name),
                    version
                );

            const auto& versionData =
                metadataCache.at(name)["versions"][version];

            if (!versionData.contains("dist") ||
                !versionData["dist"].is_object() ||
                !versionData["dist"].contains("integrity") ||
                !versionData["dist"]["integrity"].is_string() ||
                versionData["dist"]["integrity"].get<std::string>().empty()) {

                throw std::runtime_error(
                    "Missing SHA-512 integrity for " + name + "@" + version
                );
            }

            lockedPackage.integrity =
                versionData["dist"]["integrity"].get<std::string>();

            newLockfile[name] = lockedPackage;
        }

        // 1. Download and check every package first.
        // node_modules is not touched until all of them are ready.
        InstallTransaction transaction;
        std::map<std::string, std::string> newIntegrities;

        for (const auto& package : newLockfile) {
            newIntegrities[package.first] =
                package.second.integrity;
        }

        std::vector<std::string> staged =
            installer.stagePackages(
                resolvedPackages,
                newIntegrities,
                transaction
            );

        // 2. Remember the project files. If anything below fails,
        // they are put back, and then the transaction removes new packages.
        FileSnapshot manifestSnapshot("safepkg.json");
        FileSnapshot lockfileSnapshot("safepkg-lock.json");

        // 3. Commit: packages, then manifest, then lockfile.
        transaction.commit(staged);

        for (const std::string& name : requestedNames) {
            manifestManager.addDependency(
                name,
                resolvedPackages.at(name)
            );
        }

        lockfileManager.writePackages(newLockfile);

        // 4. Everything worked, so keep all of it.
        manifestSnapshot.keep();
        lockfileSnapshot.keep();
        transaction.finish();

        std::cout << "\nManifest and lockfile updated successfully!\n";
        std::cout << "Installation completed successfully!\n";

        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "Installation failed: "
                  << e.what() << '\n';
        return 1;
    }
}
