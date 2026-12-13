#include "InstallTransaction.h"

#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

InstallTransaction::InstallTransaction(
    fs::path nodeModules,
    fs::path workDirectory
) : root(std::move(nodeModules)), work(std::move(workDirectory)) {
    // A leftover work folder comes from an earlier run that was killed.
    // Packages can always be installed again, so start clean.
    std::error_code ignored;
    fs::remove_all(work, ignored);
}

InstallTransaction::~InstallTransaction() {
    std::error_code ignored;

    if (finished) {
        return;
    }

    if (!replaced.empty() || !backedUp.empty()) {
        if (!rollbackQuietly()) {
            // Keep the backups so that nothing is lost.
            std::cerr << "Warning: could not fully undo the installation. "
                      << "Old packages are kept in " << work.string() << "\n";
            return;
        }
    }

    fs::remove_all(work, ignored);
}

fs::path InstallTransaction::stagedRoot() const {
    return work / "staged";
}

fs::path InstallTransaction::backupPath(const std::string& name) const {
    return work / "backup" / name;
}

fs::path InstallTransaction::stagedPath(const std::string& name) const {
    return stagedRoot() / name;
}

fs::path InstallTransaction::downloadPath(
    const std::string& name,
    const std::string& version
) const {
    // Flatten "/" so that names with a slash stay one file.
    std::string file = name + "-" + version + ".tgz";

    for (char& c : file) {
        if (c == '/') c = '_';
    }

    return work / "downloads" / file;
}

void InstallTransaction::commit(const std::vector<std::string>& names) {
    try {
        fs::create_directories(root);

        for (const std::string& name : names) {
            fs::path target = root / name;
            fs::path staged = stagedPath(name);

            if (!fs::exists(staged)) {
                throw std::runtime_error("Nothing was staged for " + name);
            }

            // 1. Move the old copy aside, so no old files can survive.
            if (fs::exists(target)) {
                fs::create_directories(backupPath(name).parent_path());
                fs::rename(target, backupPath(name));
                backedUp.push_back(name);
            }

            // 2. Move the new copy into place.
            fs::create_directories(target.parent_path());
            fs::rename(staged, target);
            replaced.push_back(name);
        }
    }
    catch (const std::exception& e) {
        bool restored = rollbackQuietly();

        throw std::runtime_error(
            std::string("Could not install packages: ") + e.what() +
            (restored ? " (changes were undone)"
                      : " (could not fully undo; backups kept in " +
                        work.string() + ")"));
    }
}

bool InstallTransaction::rollbackQuietly() noexcept {
    bool ok = true;

    try {
        // New copies first, so the old names are free again.
        for (auto name = replaced.rbegin(); name != replaced.rend(); ++name) {
            std::error_code error;
            fs::remove_all(root / *name, error);
            if (error) ok = false;
        }

        for (auto name = backedUp.rbegin(); name != backedUp.rend(); ++name) {
            std::error_code error;
            fs::remove_all(root / *name, error);   // a half-moved new copy
            fs::rename(backupPath(*name), root / *name, error);
            if (error) ok = false;
        }
    }
    catch (...) {
        ok = false;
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
            "Could not fully undo the installation; backups are in " +
            work.string());
    }
}

void InstallTransaction::finish() {
    finished = true;

    std::error_code ignored;
    fs::remove_all(work, ignored);
}