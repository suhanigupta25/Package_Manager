#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct InstalledPackage {
    std::string name;
    std::string version;
};

struct Vulnerability {
    std::string id;
    std::string summary;
    std::string severity;      // LOW, MODERATE, HIGH, CRITICAL or UNKNOWN
    std::string fixedVersion;  // empty when OSV does not say
};

struct AuditResult {
    // "name@version" -> vulnerabilities. Packages without any are absent.
    std::map<std::string, std::vector<Vulnerability>> vulnerabilities;

    // Things the user should know about (lookups that failed, truncation).
    std::vector<std::string> warnings;
};

class OsvClient {
public:
    // The network is passed in as functions, so tests need no internet.
    using PostFunction = std::function<
        std::string(const std::string& url, const std::string& body)>;
    using GetFunction = std::function<
        std::string(const std::string& url)>;

    OsvClient(
        PostFunction post,
        GetFunction get,
        std::string baseUrl = "https://api.osv.dev"
    );

    AuditResult findVulnerabilities(
        const std::vector<InstalledPackage>& packages
    );

    // Public so that the tests can check them directly.
    static std::string buildBatchRequest(
        const std::vector<InstalledPackage>& packages
    );

    static Vulnerability parseVulnerability(
        const nlohmann::json& record,
        const InstalledPackage& package
    );

private:
    PostFunction post;
    GetFunction get;
    std::string baseUrl;
};