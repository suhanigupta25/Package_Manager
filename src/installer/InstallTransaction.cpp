
#include "InstallTransaction.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

namespace {
    std::atomic<unsigned long long> transactionCounter{0};

    fs::path createUniqueWorkDirectory(const fs::path& base) {
        fs::create_directories(base);

        while (true) {
            const auto timestamp =
                std::chrono::steady_clock::now()
                    .time_since_epoch()
                    .count();

            const auto sequence =
                transactionCounter.fetch_add(1);

            fs::path candidate =
                base /
                ("install-" + std::to_string(timestamp) +
                 "-" + std::to_string(sequence));

            std::error_code error;

            // create_directory is atomic: another process cannot
            // successfully claim the same directory.
            if (fs::create_directory(candidate, error)) {
                return candidate;
            }

            if (error && error != std::errc::file_exists) {
                throw fs::filesystem_error(
                    "Could not create transaction directory",
                    candidate,
                    error
                );
            }
        }
    }
}

InstallTransaction::InstallTransaction(
    fs::path nodeModules,
    fs::path workDirectory
)
    : root(std::move(nodeModules)),
      work(createUniqueWorkDirectory(workDirectory)) {
}

InstallTransaction::~InstallTransaction() {
    if (finished) {
        return;
    }

    if (!replaced.empty() || !backedUp.empty()) {
        if (!rollbackQuietly()) {
            std::cerr
                << "CRITICAL: Installation rollback was incomplete. "
                << "Preserved transaction data at: "
                << work << '\n';
            return;
        }
    }

    std::error_code error;
    fs::remove_all(work, error);

    if (error) {
        std::cerr
            << "Warning: Could not clean transaction directory "
            << work << ": " << error.message() << '\n';
    }
}

fs::path InstallTransaction::stagedRoot() const {
    return work / "staged";
}

fs::path InstallTransaction::backupPath(
    const std::string& name
) const {
    return work / "backup" / name;
}

fs::path InstallTransaction::stagedPath(
    const std::string& name
) const {
    return stagedRoot() / name;
}

fs::path InstallTransaction::downloadPath(
    const std::string& name,
    const std::string& version
) const {
    std::string file = name + "-" + version + ".tgz";

    for (char& c : file) {
        if (c == '/') {
            c = '_';
        }
    }

    return work / "downloads" / file;
}

const fs::path& InstallTransaction::workDirectory() const {
    return work;
}

void InstallTransaction::setCommitHookForTesting(
    CommitHook hook
) {
    commitHook = std::move(hook);
}

void InstallTransaction::commit(
    const std::vector<std::string>& names
) {
    try {
        fs::create_directories(root);

        for (std::size_t i = 0; i < names.size(); ++i) {
            const std::string& name = names[i];

            // Deterministic failure injection for tests.
            if (commitHook) {
                commitHook(i, name);
            }

            fs::path target = root / name;
            fs::path staged = stagedPath(name);

            if (!fs::exists(staged)) {
                throw std::runtime_error(
                    "Nothing was staged for " + name
                );
            }

            if (fs::exists(target)) {
                fs::path backup = backupPath(name);

                fs::create_directories(backup.parent_path());

                if (fs::exists(backup)) {
                    throw std::runtime_error(
                        "Backup already exists for " + name
                    );
                }

                fs::rename(target, backup);
                backedUp.push_back(name);
            }

            fs::create_directories(target.parent_path());

            fs::rename(staged, target);
            replaced.push_back(name);
        }
    }
    catch (const std::exception& e) {
        const bool restored = rollbackQuietly();

        throw std::runtime_error(
            std::string("Could not install packages: ") + e.what() +
            (restored
                ? " (changes were undone)"
                : " (rollback incomplete; transaction data kept at " +
                  work.string() + ")")
        );
    }
}

bool InstallTransaction::rollbackQuietly() noexcept {
    bool ok = true;

    // First remove successfully installed new package directories.
    for (auto it = replaced.rbegin(); it != replaced.rend(); ++it) {
        std::error_code error;
        fs::remove_all(root / *it, error);

        if (error) {
            ok = false;
            std::cerr << "Rollback: could not remove "
                      << (root / *it) << ": "
                      << error.message() << '\n';
        }
    }

    // Restore previous package directories.
    for (auto it = backedUp.rbegin(); it != backedUp.rend(); ++it) {
        fs::path backup = backupPath(*it);
        fs::path target = root / *it;

        std::error_code existsError;
        const bool targetExists = fs::exists(target, existsError);

        if (existsError) {
            ok = false;
            std::cerr << "Rollback: could not inspect "
                      << target << ": "
                      << existsError.message() << '\n';
            continue;
        }

        // Never delete a target blindly. If it still exists,
        // restoration is unsafe; preserve the backup.
        if (targetExists) {
            ok = false;
            std::cerr << "Rollback: destination still exists; "
                      << "preserving backup at " << backup << '\n';
            continue;
        }

        std::error_code renameError;
        fs::rename(backup, target, renameError);

        if (renameError) {
            ok = false;
            std::cerr << "Rollback: could not restore "
                      << target << " from " << backup << ": "
                      << renameError.message() << '\n';
        }
    }

    if (ok) {
        replaced.clear();
        backedUp.clear();
    }

    return ok;
}

void InstallTransaction::rollback() {
    if (!rollbackQuietly()) {
        throw std::runtime_error(
            "Could not fully undo the installation; "
            "preserved transaction data at " + work.string()
        );
    }
}

void InstallTransaction::finish() {
    if (finished) {
        return;
    }

    // The caller has decided to keep the committed installation.
    finished = true;

    std::error_code error;
    fs::remove_all(work, error);

    if (error) {
        std::cerr
            << "Warning: Installation succeeded, but transaction "
            << "backups could not be cleaned from "
            << work << ": " << error.message() << '\n';
    }
}
