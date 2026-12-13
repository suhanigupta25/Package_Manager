#pragma once

#include <filesystem>
#include <string>
#include <vector>

// Makes changing node_modules all-or-nothing.
//
//   1. Packages are downloaded and extracted into a work folder
//      (stagedPath / downloadPath). node_modules is not touched.
//   2. commit() moves the staged packages into node_modules. Anything it
//      replaces is first moved to a backup folder.
//   3. finish() throws the backups away. If finish() is never called
//      (an error, an exception), the destructor undoes the commit.
class InstallTransaction {
public:
    explicit InstallTransaction(
        std::filesystem::path nodeModules = "node_modules",
        std::filesystem::path workDirectory = ".safepkg-tmp"
    );

    // Not copyable: two objects must never undo the same commit.
    InstallTransaction(const InstallTransaction&) = delete;
    InstallTransaction& operator=(const InstallTransaction&) = delete;

    ~InstallTransaction();

    // Where to extract one package, and where to save its tarball.
    std::filesystem::path stagedPath(const std::string& name) const;
    std::filesystem::path downloadPath(
        const std::string& name,
        const std::string& version
    ) const;

    // Move staged packages into node_modules. On failure it undoes what
    // it already did and throws.
    void commit(const std::vector<std::string>& names);

    // Undo commit(): remove the new packages, put the old ones back.
    void rollback();

    // Keep the result: delete backups and the work folder.
    void finish();

private:
    std::filesystem::path root;
    std::filesystem::path work;
    std::vector<std::string> backedUp;   // old copies moved aside
    std::vector<std::string> replaced;   // new copies now in node_modules
    bool finished = false;

    std::filesystem::path stagedRoot() const;
    std::filesystem::path backupPath(const std::string& name) const;

    // Returns false if something could not be restored.
    bool rollbackQuietly() noexcept;
};