#pragma once

#include <cstdlib>
#include <string>

// The npm registry address. SAFEPKG_REGISTRY_URL lets tests use a local
// fake registry instead of the real one.
inline std::string registryBaseUrl() {
    const char* custom = std::getenv("SAFEPKG_REGISTRY_URL");
    std::string url = custom ? custom : "https://registry.npmjs.org";

    while (!url.empty() && url.back() == '/') {
        url.pop_back();
    }

    return url;
}