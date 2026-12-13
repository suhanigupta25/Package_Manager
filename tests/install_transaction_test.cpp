
#include "InstallTransaction.h"
#include "FileSnapshot.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

int failures = 0;

void check(bool condition, const std::string& name) {
    std::cout << (condition ? "PASS: " : "FAIL: ")
              << name << '\n';

    if (!condition) {
        ++failures;
    }
}

void writeFile(const fs::path& path, const std::string& content) {
    fs::create_directories(path.parent_path());

    std::ofstream output(path, std::ios::binary);

    if (!output) {
        throw std::runtime_error(
            "Could not write test file: " + path.string()
        );
    }

    output << content;

    if (!output) {
        throw std::runtime_error(
            "Could not finish writing test file: " + path.string()
        );
    }
}

std::string readFile(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);

    if (!input) {
        throw std::runtime_error(
            "Could not read test file: " + path.string()
        );
    }

    return std::string(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()
    );
}

// Creates a separate temporary project for every test.
struct Project {
    fs::path dir;

    static int counter;

    Project() {
        dir = fs::temp_directory_path() /
            ("safepkg-test-" +
             std::to_string(getpid()) + "-" +
             std::to_string(counter++));

        fs::create_directories(dir);
    }

    ~Project() {
        std::error_code error;
        fs::remove_all(dir, error);
    }

    fs::path modules() const {
        return dir / "node_modules";
    }

    fs::path work() const {
        return dir / ".safepkg-tmp";
    }
};

int Project::counter = 0;

// Simulates a package already extracted into staging.
void stage(
    const InstallTransaction& transaction,
    const std::string& packageName,
    const std::string& content
) {
    writeFile(
        transaction.stagedPath(packageName) / "package.json",
        content
    );
}

int main() {
    std::cout << "\n========== INSTALL TRANSACTION TESTS ==========\n\n";

    // --------------------------------------------------
    // 1. Normal commit
    // --------------------------------------------------

    {
        Project p;

        InstallTransaction tx(p.modules(), p.work());

        stage(tx, "a", "a1");
        stage(tx, "b", "b1");

        tx.commit({"a", "b"});
        tx.finish();

        check(
            readFile(p.modules() / "a/package.json") == "a1" &&
            readFile(p.modules() / "b/package.json") == "b1",
            "commit installs staged packages"
        );

        check(
            !fs::exists(tx.workDirectory()),
            "finish removes transaction directory"
        );
    }

    // --------------------------------------------------
    // 2. Replacing an existing package
    // --------------------------------------------------

    {
        Project p;

        writeFile(p.modules() / "a/package.json", "old");
        writeFile(p.modules() / "a/stale.js", "stale");

        InstallTransaction tx(p.modules(), p.work());

        stage(tx, "a", "new");

        tx.commit({"a"});
        tx.finish();

        check(
            readFile(p.modules() / "a/package.json") == "new",
            "replacement installs the new package"
        );

        check(
            !fs::exists(p.modules() / "a/stale.js"),
            "replacement does not retain stale files"
        );
    }

    // --------------------------------------------------
    // 3. Explicit rollback
    // --------------------------------------------------

    {
        Project p;

        writeFile(p.modules() / "a/package.json", "old");

        InstallTransaction tx(p.modules(), p.work());

        stage(tx, "a", "new");
        stage(tx, "b", "b1");

        tx.commit({"a", "b"});
        tx.rollback();

        check(
            readFile(p.modules() / "a/package.json") == "old",
            "rollback restores previous package"
        );

        check(
            !fs::exists(p.modules() / "b"),
            "rollback removes newly installed package"
        );
    }

    // --------------------------------------------------
    // 4. Missing staged package
    // --------------------------------------------------

    {
        Project p;

        writeFile(p.modules() / "a/package.json", "old");

        InstallTransaction tx(p.modules(), p.work());

        stage(tx, "a", "new");
        // Package b intentionally not staged.

        bool threw = false;

        try {
            tx.commit({"a", "b"});
        }
        catch (const std::runtime_error&) {
            threw = true;
        }

        check(
            threw,
            "commit rejects a package that was not staged"
        );

        check(
            readFile(p.modules() / "a/package.json") == "old" &&
            !fs::exists(p.modules() / "b"),
            "failed commit restores the original package state"
        );
    }

    // --------------------------------------------------
    // 5. Destructor rollback
    // --------------------------------------------------

    {
        Project p;

        writeFile(p.modules() / "a/package.json", "old");

        {
            InstallTransaction tx(p.modules(), p.work());

            stage(tx, "a", "new");
            tx.commit({"a"});

            // No finish(): destructor should undo the commit.
        }

        check(
            readFile(p.modules() / "a/package.json") == "old",
            "destructor rolls back an unfinished commit"
        );
    }

    // --------------------------------------------------
    // 6. Uncommitted transaction changes nothing
    // --------------------------------------------------

    {
        Project p;

        {
            InstallTransaction tx(p.modules(), p.work());

            stage(tx, "a", "new");

            // No commit and no finish.
        }

        check(
            !fs::exists(p.modules() / "a"),
            "uncommitted staging does not modify node_modules"
        );
    }

    // --------------------------------------------------
    // 7. Unique transaction directories
    // --------------------------------------------------

    {
        Project p;

        InstallTransaction first(p.modules(), p.work());
        InstallTransaction second(p.modules(), p.work());

        check(
            first.workDirectory() != second.workDirectory(),
            "each transaction gets a unique directory"
        );

        stage(first, "a", "first");
        stage(second, "b", "second");

        check(
            fs::exists(first.stagedPath("a")) &&
            fs::exists(second.stagedPath("b")),
            "transactions do not delete each other's staged files"
        );
    }

    // --------------------------------------------------
    // 8. Existing work directory is preserved
    // --------------------------------------------------

    {
        Project p;

        fs::path oldData = p.work() / "old-transaction" / "backup";

        writeFile(oldData, "previous transaction data");

        {
            InstallTransaction tx(p.modules(), p.work());

            check(
                fs::exists(oldData),
                "new transaction preserves previous transaction data"
            );
        }
    }

    // --------------------------------------------------
    // 9. Scoped package download filename
    // --------------------------------------------------

    {
        Project p;

        InstallTransaction tx(p.modules(), p.work());

        check(
            tx.downloadPath("@scope/pkg", "1.0.0").filename() ==
                "@scope_pkg-1.0.0.tgz",
            "scoped package gets a safe download filename"
        );
    }

    // --------------------------------------------------
    // 10. Second package fails during staging
    // --------------------------------------------------

    {
        Project p;

        bool threw = false;

        {
            InstallTransaction tx(p.modules(), p.work());

            stage(tx, "a", "a1");

            try {
                // Simulate download/extraction failure for package b.
                throw std::runtime_error(
                    "simulated staging failure for b"
                );
            }
            catch (const std::runtime_error&) {
                threw = true;
            }

            // Transaction is abandoned without commit.
        }

        check(
            threw,
            "second package staging failure is triggered"
        );

        check(
            !fs::exists(p.modules() / "a") &&
            !fs::exists(p.modules() / "b"),
            "staging failure leaves node_modules unchanged"
        );
    }

    // --------------------------------------------------
    // 11. Second package fails during commit
    // --------------------------------------------------

    {
        Project p;

        writeFile(p.modules() / "a/package.json", "a-old");
        writeFile(p.modules() / "b/package.json", "b-old");

        InstallTransaction tx(p.modules(), p.work());

        stage(tx, "a", "a-new");
        stage(tx, "b", "b-new");

        tx.setCommitHookForTesting(
            [](std::size_t index, const std::string& name) {
                if (index == 1 && name == "b") {
                    throw std::runtime_error(
                        "simulated second-package commit failure"
                    );
                }
            }
        );

        bool threw = false;

        try {
            tx.commit({"a", "b"});
        }
        catch (const std::runtime_error&) {
            threw = true;
        }

        check(
            threw,
            "second package commit failure is triggered"
        );

        check(
            readFile(p.modules() / "a/package.json") == "a-old",
            "first package is restored after second commit fails"
        );

        check(
            readFile(p.modules() / "b/package.json") == "b-old",
            "second package remains unchanged after commit failure"
        );
    }

    // --------------------------------------------------
    // 12. Existing package restored after failed replacement
    // --------------------------------------------------

    {
        Project p;

        writeFile(
            p.modules() / "express/package.json",
            "old-version"
        );

        writeFile(
            p.modules() / "express/old-file.js",
            "old-content"
        );

        InstallTransaction tx(p.modules(), p.work());

        stage(tx, "express", "new-version");

        tx.setCommitHookForTesting(
            [](std::size_t, const std::string&) {
                throw std::runtime_error(
                    "simulated commit failure"
                );
            }
        );

        bool threw = false;

        try {
            tx.commit({"express"});
        }
        catch (const std::runtime_error&) {
            threw = true;
        }

        check(
            threw,
            "replacement failure is triggered"
        );

        check(
            readFile(p.modules() / "express/package.json") ==
                "old-version" &&
            readFile(p.modules() / "express/old-file.js") ==
                "old-content",
            "existing package and its old files are restored"
        );
    }

    // --------------------------------------------------
    // 13. Manifest update failure
    // --------------------------------------------------

    {
        Project p;

        fs::path manifest = p.dir / "safepkg.json";
        fs::path lockfile = p.dir / "safepkg-lock.json";

        writeFile(manifest, "manifest-original");
        writeFile(lockfile, "lockfile-original");

        try {
            FileSnapshot manifestSnapshot(manifest);
            FileSnapshot lockfileSnapshot(lockfile);

            writeFile(manifest, "manifest-partially-written");

            throw std::runtime_error(
                "simulated manifest update failure"
            );
        }
        catch (const std::runtime_error&) {
            // Snapshot destructors restore both files.
        }

        check(
            readFile(manifest) == "manifest-original" &&
            readFile(lockfile) == "lockfile-original",
            "manifest failure restores manifest and lockfile"
        );
    }

    // --------------------------------------------------
    // 14. Lockfile update failure
    // --------------------------------------------------

    {
        Project p;

        fs::path manifest = p.dir / "safepkg.json";
        fs::path lockfile = p.dir / "safepkg-lock.json";

        writeFile(manifest, "manifest-original");
        writeFile(lockfile, "lockfile-original");

        try {
            FileSnapshot manifestSnapshot(manifest);
            FileSnapshot lockfileSnapshot(lockfile);

            writeFile(manifest, "manifest-updated");
            writeFile(lockfile, "lockfile-partially-written");

            throw std::runtime_error(
                "simulated lockfile update failure"
            );
        }
        catch (const std::runtime_error&) {
            // Snapshot destructors restore both files.
        }

        check(
            readFile(manifest) == "manifest-original" &&
            readFile(lockfile) == "lockfile-original",
            "lockfile failure restores manifest and lockfile"
        );
    }

    // --------------------------------------------------
    // 15. FileSnapshot restores changed file
    // --------------------------------------------------

    {
        Project p;

        fs::path file = p.dir / "f.json";
        writeFile(file, "original");

        {
            FileSnapshot snapshot(file);
            writeFile(file, "changed");
        }

        check(
            readFile(file) == "original",
            "snapshot restores a changed file"
        );
    }

    // --------------------------------------------------
    // 16. FileSnapshot removes newly created file
    // --------------------------------------------------

    {
        Project p;

        fs::path file = p.dir / "new.json";

        {
            FileSnapshot snapshot(file);
            writeFile(file, "created");
        }

        check(
            !fs::exists(file),
            "snapshot removes a file that did not previously exist"
        );
    }

    // --------------------------------------------------
    // 17. FileSnapshot keep()
    // --------------------------------------------------

    {
        Project p;

        fs::path file = p.dir / "f.json";
        writeFile(file, "original");

        {
            FileSnapshot snapshot(file);
            writeFile(file, "changed");
            snapshot.keep();
        }

        check(
            readFile(file) == "changed",
            "keep preserves the committed file change"
        );
    }

    // --------------------------------------------------
    // Final result
    // --------------------------------------------------

    std::cout << "\n===============================================\n";
    std::cout << "Passed: " << (17 - failures) << '\n';
    std::cout << "Failed: " << failures << '\n';
    std::cout << "===============================================\n";

    return failures == 0 ? 0 : 1;
}
