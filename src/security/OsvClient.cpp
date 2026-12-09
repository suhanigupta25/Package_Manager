#include "OsvClient.h"
#include "VersionResolver.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>

using json = nlohmann::json;

namespace {

// OSV accepts many queries per request. Its documentation gives no limit,
// so we stay with a conservative size.
const size_t BATCH_SIZE = 100;

// Ids go into a URL, so only accept the characters real ids contain.
bool isSafeId(const std::string& id) {
    if (id.empty() || id.size() > 100) {
        return false;
    }

    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '-' || c == '_' || c == '.' ||
               c == ':';
    });
}

std::string keyOf(const InstalledPackage& package) {
    return package.name + "@" + package.version;
}

// The lowest "fixed" version above the installed one, or "".
std::string chooseFixedVersion(
    const std::vector<std::string>& candidates,
    const std::string& installed
) {
    std::string best;

    try {
        Version current = VersionResolver::parseVersion(installed);
        Version bestVersion{0, 0, 0};

        for (const auto& candidate : candidates) {
            Version version = VersionResolver::parseVersion(candidate);

            if (VersionResolver::compareVersions(version, current) <= 0) {
                continue;
            }

            if (best.empty() ||
                VersionResolver::compareVersions(version, bestVersion) < 0) {
                best = candidate;
                bestVersion = version;
            }
        }
    }
    catch (const std::exception&) {
        return "";   // unusual version text: better no hint than a wrong one
    }

    return best;
}

}

OsvClient::OsvClient(
    PostFunction post,
    GetFunction get,
    std::string baseUrl
) : post(std::move(post)), get(std::move(get)),
    baseUrl(std::move(baseUrl)) {}


std::string OsvClient::buildBatchRequest(
    const std::vector<InstalledPackage>& packages
) {
    json queries = json::array();

    for (const auto& package : packages) {
        queries.push_back({
            {"package", {{"ecosystem", "npm"}, {"name", package.name}}},
            {"version", package.version}
        });
    }

    return json{{"queries", queries}}.dump();
}


Vulnerability OsvClient::parseVulnerability(
    const json& record,
    const InstalledPackage& package
) {
    Vulnerability vuln;
    vuln.severity = "UNKNOWN";

    if (record.contains("id") && record["id"].is_string()) {
        vuln.id = record["id"].get<std::string>();
    }

    if (record.contains("summary") && record["summary"].is_string()) {
        vuln.summary = record["summary"].get<std::string>();
    }

    // GitHub advisories carry a plain label here.
    if (record.contains("database_specific") &&
        record["database_specific"].is_object() &&
        record["database_specific"].contains("severity") &&
        record["database_specific"]["severity"].is_string()) {

        std::string label =
            record["database_specific"]["severity"].get<std::string>();

        std::transform(label.begin(), label.end(), label.begin(),
                       [](unsigned char c) { return std::toupper(c); });

        if (label == "LOW" || label == "MODERATE" || label == "HIGH" ||
            label == "CRITICAL") {
            vuln.severity = label;
        }
    }

    // Collect every "fixed" event that belongs to this npm package.
    std::vector<std::string> fixed;

    if (record.contains("affected") && record["affected"].is_array()) {
        for (const auto& affected : record["affected"]) {
            if (!affected.is_object() || !affected.contains("package") ||
                !affected["package"].is_object()) {
                continue;
            }

            const json& pkg = affected["package"];

            if (pkg.value("ecosystem", "") != "npm" ||
                pkg.value("name", "") != package.name ||
                !affected.contains("ranges") ||
                !affected["ranges"].is_array()) {
                continue;
            }

            for (const auto& range : affected["ranges"]) {
                if (!range.contains("events") ||
                    !range["events"].is_array()) {
                    continue;
                }

                for (const auto& event : range["events"]) {
                    if (event.contains("fixed") && event["fixed"].is_string()) {
                        fixed.push_back(event["fixed"].get<std::string>());
                    }
                }
            }
        }
    }

    vuln.fixedVersion = chooseFixedVersion(fixed, package.version);
    return vuln;
}


AuditResult OsvClient::findVulnerabilities(
    const std::vector<InstalledPackage>& packages
) {
    AuditResult result;

    // Step 1: one batch request per chunk gives vulnerability ids only.
    std::map<std::string, std::vector<std::string>> idsByPackage;

    for (size_t start = 0; start < packages.size(); start += BATCH_SIZE) {
        size_t end = std::min(start + BATCH_SIZE, packages.size());
        std::vector<InstalledPackage> chunk(
            packages.begin() + static_cast<std::ptrdiff_t>(start),
            packages.begin() + static_cast<std::ptrdiff_t>(end));

        json response = json::parse(
            post(baseUrl + "/v1/querybatch", buildBatchRequest(chunk)));

        // The answers come in the same order as the questions.
        if (!response.contains("results") ||
            !response["results"].is_array() ||
            response["results"].size() != chunk.size()) {
            throw std::runtime_error(
                "Unexpected response from the OSV batch API");
        }

        for (size_t i = 0; i < chunk.size(); ++i) {
            const json& entry = response["results"][i];

            if (entry.contains("next_page_token")) {
                result.warnings.push_back(
                    "Results for " + keyOf(chunk[i]) +
                    " were truncated by OSV; some vulnerabilities may be missing.");
            }

            if (!entry.contains("vulns") || !entry["vulns"].is_array()) {
                continue;
            }

            for (const auto& vuln : entry["vulns"]) {
                if (vuln.contains("id") && vuln["id"].is_string()) {
                    idsByPackage[keyOf(chunk[i])].push_back(
                        vuln["id"].get<std::string>());
                }
            }
        }
    }

    // Step 2: fetch the details once per unique id.
    std::map<std::string, json> details;
    std::set<std::string> failed;

    for (const auto& entry : idsByPackage) {
        for (const auto& id : entry.second) {
            if (details.count(id) || failed.count(id)) {
                continue;
            }

            try {
                if (!isSafeId(id)) {
                    throw std::runtime_error("unsafe id");
                }
                details[id] = json::parse(get(baseUrl + "/v1/vulns/" + id));
            }
            catch (const std::exception&) {
                failed.insert(id);
                result.warnings.push_back(
                    "Could not load details for " + id +
                    "; it is listed with unknown severity.");
            }
        }
    }

    // Step 3: combine. A vulnerability whose lookup failed is still reported.
    for (const auto& package : packages) {
        auto found = idsByPackage.find(keyOf(package));

        if (found == idsByPackage.end()) {
            continue;
        }

        std::set<std::string> seen;

        for (const auto& id : found->second) {
            if (!seen.insert(id).second) {
                continue;
            }

            Vulnerability vuln;

            if (details.count(id)) {
                vuln = parseVulnerability(details[id], package);
            }

            if (vuln.id.empty()) {
                vuln.id = id;
                vuln.severity = "UNKNOWN";
            }

            result.vulnerabilities[keyOf(package)].push_back(vuln);
        }
    }

    return result;
}