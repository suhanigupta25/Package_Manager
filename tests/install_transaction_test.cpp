#include "InstallTransaction.h"
#include "FileSnapshot.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

int failures = 0;

void check(bool condition, const char* name) {
    std::cout << (condition ? "PASS " : "FAIL ") << name << '\n';
    if (!condition) ++failures;
}

void writeFile(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << text;
}

std::string readFile(const fs::path& path) {
    std::ifstream input(path);
    return std::string(std::istreambuf_iterator<char>(input), {});
}

// A fresh project folder for each test.
struct Project {
    fs::path dir = fs::temp_directory_path() /
                   ("safepkg-test-" + std::to_string(getpid()) + "-" +
                    std::to_string(counter++));
    Project() { fs::remove_all(dir); fs::create_directories(dir); }
    ~Project() { std::error_code e; fs::remove_all(dir, e); }
    fs::path modules() const { return dir / "node_modules"; }
    fs::path work() const { return dir / ".work"; }
    static int counter;
};
int Project::counter = 0;

void stage(const InstallTransaction& tx, const std::string& name,
           const std::string& content) {
    writeFile(tx.stagedPath(name) / "package.json", content);
}

int main() {
    {
        Project p;
        InstallTransaction tx(p.modules(), p.work());
        stage(tx, "a", "a1");
        stage(tx, "b", "b1");
        tx.commit({"a", "b"});
        tx.finish();
        check(readFile(p.modules() / "a/package.json") == "a1" &&
              readFile(p.modules() / "b/package.json") == "b1",
              "commit moves staged packages into node_modules");
        check(!fs::exists(p.work()), "finish removes the work folder");
    }

    {
        Project p;
        writeFile(p.modules() / "a/package.json", "old");
        writeFile(p.modules() / "a/stale.js", "stale");
        InstallTransaction tx(p.modules(), p.work());
        stage(tx, "a", "new");
        tx.commit({"a"});
        tx.finish();
        check(readFile(p.modules() / "a/package.json") == "new" &&
              !fs::exists(p.modules() / "a/stale.js"),
              "a replaced package keeps no stale files");
    }

    {
        Project p;
        writeFile(p.modules() / "a/package.json", "old");
        InstallTransaction tx(p.modules(), p.work());
        stage(tx, "a", "new");
        stage(tx, "b", "b1");
        tx.commit({"a", "b"});
        tx.rollback();
        check(readFile(p.modules() / "a/package.json") == "old" &&
              !fs::exists(p.modules() / "b"),
              "rollback restores old packages and removes new ones");
    }

    {
        Project p;
        writeFile(p.modules() / "a/package.json", "old");
        InstallTransaction tx(p.modules(), p.work());
        stage(tx, "a", "new");          // "b" is never staged
        bool threw = false;
        try { tx.commit({"a", "b"}); }
        catch (const std::runtime_error&) { threw = true; }
        check(threw, "commit fails when something was not staged");
        check(readFile(p.modules() / "a/package.json") == "old" &&
              !fs::exists(p.modules() / "b"),
              "a failed commit leaves node_modules as it was");
    }

    {
        Project p;
        writeFile(p.modules() / "a/package.json", "old");
        {
            InstallTransaction tx(p.modules(), p.work());
            stage(tx, "a", "new");
            tx.commit({"a"});
            // Leaves the scope without finish(): as if an error was thrown.
        }
        check(readFile(p.modules() / "a/package.json") == "old",
              "leaving without finish() undoes the commit");
        check(!fs::exists(p.work()), "and cleans the work folder");
    }

    {
        Project p;
        {
            InstallTransaction tx(p.modules(), p.work());
            stage(tx, "a", "new");
            // never committed
        }
        check(!fs::exists(p.modules() / "a") && !fs::exists(p.work()),
              "an uncommitted transaction changes nothing");
    }

    {
        Project p;
        fs::create_directories(p.work() / "staged/old-run");
        InstallTransaction tx(p.modules(), p.work());
        check(!fs::exists(p.work() / "staged/old-run"),
              "leftovers of a killed run are cleared");
    }

    {
        Project p;
        InstallTransaction tx(p.modules(), p.work());
        check(tx.downloadPath("@scope/pkg", "1.0.0").filename() ==
              "@scope_pkg-1.0.0.tgz", "scoped names give one file name");
    }

    // ---- FileSnapshot ----
    {
        Project p;
        writeFile(p.dir / "f.json", "original");
        {
            FileSnapshot snapshot(p.dir / "f.json");
            writeFile(p.dir / "f.json", "changed");
        }
        check(readFile(p.dir / "f.json") == "original",
              "snapshot restores a changed file");
    }

    {
        Project p;
        {
            FileSnapshot snapshot(p.dir / "new.json");
            writeFile(p.dir / "new.json", "created");
        }
        check(!fs::exists(p.dir / "new.json"),
              "snapshot removes a file that did not exist");
    }

    {
        Project p;
        writeFile(p.dir / "f.json", "original");
        {
            FileSnapshot snapshot(p.dir / "f.json");
            writeFile(p.dir / "f.json", "changed");
            snapshot.keep();
        }
        check(readFile(p.dir / "f.json") == "changed",
              "keep() keeps the change");
    }

    return failures == 0 ? 0 : 1;
}