#pragma once

#include <string>

// SHA-512 of a file, written the way npm writes it: base64 text.
std::string sha512Base64OfFile(const std::string& filePath);

// SHA-512 of a string, base64 text. Used by the tests.
std::string sha512Base64OfText(const std::string& text);

// Checks a downloaded file against the "integrity" value from the registry
// (looks like "sha512-<base64>"). Returns normally if it matches.
// Throws std::runtime_error if it does not match, or if the value has no
// algorithm we support.
void verifyIntegrity(const std::string& filePath,
                     const std::string& integrity);