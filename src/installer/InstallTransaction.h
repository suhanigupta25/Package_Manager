
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class InstallTransaction {
public:
    using CommitHook =
        std::function<void(std::size_t, const std::string&)>;

    explicit InstallTransaction(
        std::filesystem::path nodeModules = "node_modules",
        std::filesystem::path workDirectory = ".safepkg-tmp"
    );

    InstallTransaction(const InstallTransaction&) = delete;
    InstallTransaction& operator=(const InstallTransaction&) = delete;

    ~InstallTransaction();

    std::filesystem::path stagedPath(const std::string& name) const;

    std::filesystem::path downloadPath(
        const std::string& name,
        const std::string& version
    ) const;

    // Exposed for diagnostics and tests.
    const std::filesystem::path& workDirectory() const;

    // Test seam: called immediately before each package commit.
    void setCommitHookForTesting(CommitHook hook);

    void commit(const std::vector<std::string>& names);
    void rollback();
    void finish();

private:
    std::filesystem::path root;
    std::filesystem::path work;

    std::vector<std::string> backedUp;
    std::vector<std::string> replaced;

    CommitHook commitHook;
    bool finished = false;

    std::filesystem::path stagedRoot() const;
    std::filesystem::path backupPath(const std::string& name) const;

    bool rollbackQuietly() noexcept;
};
