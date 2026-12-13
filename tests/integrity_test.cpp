#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "Integrity.h"

namespace fs = std::filesystem;

static int passed = 0;
static int failed = 0;

static void check(bool ok, const std::string& name) {
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    ok ? ++passed : ++failed;
}

static bool throwsWith(const std::string& file, const std::string& integrity,
                       const std::string& words) {
    try {
        verifyIntegrity(file, integrity);
    } catch (const std::runtime_error& e) {
        return std::string(e.what()).find(words) != std::string::npos;
    }
    return false;
}

static void writeFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

int main() {
    // Known answers computed with Python's hashlib.
    check(sha512Base64OfText("") ==
          "z4PhNX7vuL3xVChQ1m2AB9Yg5AULVxXcg/SpIdNs6c5H0NE8XYXysP+DGNKHfuwvY7kxvUdBeoGlODJ6+SfaPg==",
          "empty text");
    check(sha512Base64OfText("abc") ==
          "3a81oZNherrMQXNJriBBMRLm+k6JqX6iCp7u5ktV05ohkpkqJ0/BqDa6PCOj/uu9RU1EI2Q86A4qmslPpUyknw==",
          "abc");
    check(sha512Base64OfText(std::string(1000, 'a')) ==
          "Z7pVNaRuP4bb++2Mu68BJcdu1Un/iwueA+DIjPkPpjT6exK0fXe2lN5Iis6NmmWWfclt9ZlyfTKSqNnUR3Cclw==",
          "1000 bytes (many blocks)");
    check(sha512Base64OfText(std::string(111, 'x')) ==
          "mioSCCXCMZhndY7Cd5JPb6olSWi/dSBG2s3ZSNitKZsQNZ/QS/19OBC1+hsWopQjYTi6/5gcu4UkhHgFOsTT3Q==",
          "111 bytes (padding fits in one block)");
    check(sha512Base64OfText(std::string(112, 'x')) ==
          "o3IrUV70DJEPJBn24NqMpR1BARTOYnL6rmQEX56fYw5/qN1aMkPJhguJnRSMPaS8D54HRUVCYE0DC7VVMf4NWw==",
          "112 bytes (padding needs a second block)");
    check(sha512Base64OfText(std::string(128, 'x')) ==
          "4uIvhCK1SwbjXD6jCjg9Heeo+8J5kpIwdBAxFwINjdcCTD7PfW0aFabeWnX/MvtIa56M7UwC/+BYIr8stzTQ4A==",
          "128 bytes (exactly one block)");

    fs::path dir = fs::temp_directory_path() / "safepkg_integrity_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::string file = (dir / "data.tgz").string();
    writeFile(file, std::string(200000, 'q'));  // bigger than the read buffer

    std::string good = sha512Base64OfText(std::string(200000, 'q'));
    check(sha512Base64OfFile(file) == good, "file hash equals text hash");

    bool ok = true;
    try { verifyIntegrity(file, "sha512-" + good); } catch (...) { ok = false; }
    check(ok, "matching integrity passes");

    check(throwsWith(file, "sha512-" + sha512Base64OfText("other"), "Integrity check failed"),
          "wrong hash is rejected");

    ok = true;
    try { verifyIntegrity(file, "sha1-abcd sha512-" + good); } catch (...) { ok = false; }
    check(ok, "any matching sha512 entry is enough");

    ok = true;
    try { verifyIntegrity(file, "sha512-" + good + "?opt=1"); } catch (...) { ok = false; }
    check(ok, "options after the hash are ignored");

    check(throwsWith(file, "sha1-abcd", "no sha512"), "sha1 only is not trusted");
    check(throwsWith(file, "", "no sha512"), "empty value is not trusted");
    check(throwsWith(file, "garbage", "no sha512"), "garbage value is not trusted");

    check(throwsWith((dir / "missing.tgz").string(), "sha512-" + good, "Could not open"),
          "missing file is an error");

    writeFile(file, std::string(200000, 'q') + "!");
    check(throwsWith(file, "sha512-" + good, "Integrity check failed"),
          "one extra byte is detected");

    fs::remove_all(dir);
    std::cout << "\nPassed: " << passed << "\nFailed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}