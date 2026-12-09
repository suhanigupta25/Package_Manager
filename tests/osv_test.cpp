#include "OsvClient.h"
#include "AuditReport.h"

#include <iostream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int failures = 0;

void check(bool condition, const char* name) {
    std::cout << (condition ? "PASS " : "FAIL ") << name << '\n';
    if (!condition) ++failures;
}

// A GitHub-style advisory for lodash.
const char* LODASH_ADVISORY = R"({
    "id": "GHSA-lodash-1",
    "summary": "Prototype pollution in lodash",
    "database_specific": {"severity": "HIGH"},
    "affected": [{
        "package": {"ecosystem": "npm", "name": "lodash"},
        "ranges": [{"type": "SEMVER", "events": [
            {"introduced": "0"}, {"fixed": "4.17.12"}]},
          {"type": "SEMVER", "events": [
            {"introduced": "4.17.13"}, {"fixed": "4.17.21"}]}]
    }]
})";

int main() {
    // ---- request building ----
    json request = json::parse(OsvClient::buildBatchRequest(
        {{"lodash", "4.17.15"}, {"chalk", "5.0.0"}}));
    check(request["queries"].size() == 2 &&
          request["queries"][0]["package"]["ecosystem"] == "npm" &&
          request["queries"][0]["package"]["name"] == "lodash" &&
          request["queries"][0]["version"] == "4.17.15",
          "batch request shape");

    // ---- parsing one advisory ----
    Vulnerability v = OsvClient::parseVulnerability(
        json::parse(LODASH_ADVISORY), {"lodash", "4.17.15"});
    check(v.id == "GHSA-lodash-1" && v.severity == "HIGH" &&
          v.summary == "Prototype pollution in lodash",
          "reads id, summary and severity");
    check(v.fixedVersion == "4.17.21", "picks the fix above the installed version");

    v = OsvClient::parseVulnerability(
        json::parse(LODASH_ADVISORY), {"lodash", "4.17.0"});
    check(v.fixedVersion == "4.17.12", "picks the lowest fix above the installed version");

    v = OsvClient::parseVulnerability(
        json::parse(LODASH_ADVISORY), {"lodash", "9.0.0"});
    check(v.fixedVersion.empty(), "no fix above the installed version");

    v = OsvClient::parseVulnerability(
        json::parse(LODASH_ADVISORY), {"other", "1.0.0"});
    check(v.fixedVersion.empty(), "ignores other packages' fixes");

    v = OsvClient::parseVulnerability(json::parse(R"({"id": "X-1"})"), {"a", "1.0.0"});
    check(v.severity == "UNKNOWN" && v.fixedVersion.empty(), "missing fields give unknown");

    v = OsvClient::parseVulnerability(json::parse(
        R"({"id":"X-2","database_specific":{"severity":"high"}})"), {"a", "1.0.0"});
    check(v.severity == "HIGH", "severity is case-insensitive");

    v = OsvClient::parseVulnerability(json::parse(
        R"({"id":"X-3","database_specific":{"severity":"banana"}})"), {"a", "1.0.0"});
    check(v.severity == "UNKNOWN", "unknown severity label");

    // ---- the whole flow with a fake OSV ----
    int posts = 0;
    int gets = 0;
    std::vector<std::string> urls;

    auto fakePost = [&](const std::string&, const std::string& body) {
        ++posts;
        json queries = json::parse(body)["queries"];
        json results = json::array();
        for (const auto& q : queries) {
            json entry = json::object();
            if (q["package"]["name"] == "lodash") {
                entry["vulns"] = json::array({{{"id", "GHSA-lodash-1"}, {"modified", "x"}}});
            }
            results.push_back(entry);
        }
        return json{{"results", results}}.dump();
    };
    auto fakeGet = [&](const std::string& url) {
        ++gets;
        urls.push_back(url);
        if (url.find("GHSA-lodash-1") == std::string::npos) {
            throw std::runtime_error("HTTP error: 404");
        }
        return std::string(LODASH_ADVISORY);
    };

    OsvClient client(fakePost, fakeGet, "http://osv.test");

    auto result = client.findVulnerabilities(
        {{"chalk", "5.0.0"}, {"lodash", "4.17.15"}});
    check(result.vulnerabilities.size() == 1 &&
          result.vulnerabilities.count("lodash@4.17.15") == 1,
          "only vulnerable packages are reported");
    check(result.vulnerabilities["lodash@4.17.15"][0].fixedVersion == "4.17.21",
          "details are combined with the package");
    check(urls.size() == 1 && urls[0] == "http://osv.test/v1/vulns/GHSA-lodash-1",
          "details URL");

    posts = 0; gets = 0;
    result = client.findVulnerabilities({});
    check(posts == 0 && result.vulnerabilities.empty(), "no packages, no requests");

    // The same advisory for two versions of a package is fetched once.
    posts = 0; gets = 0;
    result = client.findVulnerabilities(
        {{"lodash", "4.17.15"}, {"lodash", "4.17.16"}});
    check(gets == 1 && result.vulnerabilities.size() == 2,
          "advisory details fetched once");

    // 250 packages are sent as 3 batches.
    posts = 0;
    std::vector<InstalledPackage> many;
    for (int i = 0; i < 250; ++i) many.push_back({"pkg" + std::to_string(i), "1.0.0"});
    result = client.findVulnerabilities(many);
    check(posts == 3 && result.vulnerabilities.empty(), "large lists are split into batches");

    // ---- failures ----
    auto badCount = [](const std::string&, const std::string&) {
        return std::string(R"({"results": []})");
    };
    OsvClient broken(badCount, fakeGet, "http://osv.test");
    bool threw = false;
    try { broken.findVulnerabilities({{"a", "1.0.0"}}); }
    catch (const std::runtime_error&) { threw = true; }
    check(threw, "response of the wrong length is an error");

    threw = false;
    OsvClient offline([](const std::string&, const std::string&) -> std::string {
        throw std::runtime_error("HTTP request failed: no network");
    }, fakeGet, "http://osv.test");
    try { offline.findVulnerabilities({{"a", "1.0.0"}}); }
    catch (const std::runtime_error&) { threw = true; }
    check(threw, "network failure on the batch request is an error");

    threw = false;
    OsvClient garbage([](const std::string&, const std::string&) {
        return std::string("<html>not json</html>");
    }, fakeGet, "http://osv.test");
    try { garbage.findVulnerabilities({{"a", "1.0.0"}}); }
    catch (const std::exception&) { threw = true; }
    check(threw, "non-JSON response is an error");

    // A failed detail lookup must not hide the vulnerability.
    OsvClient noDetails(fakePost, [](const std::string&) -> std::string {
        throw std::runtime_error("HTTP error: 500");
    }, "http://osv.test");
    result = noDetails.findVulnerabilities({{"lodash", "4.17.15"}});
    check(result.vulnerabilities["lodash@4.17.15"].size() == 1 &&
          result.vulnerabilities["lodash@4.17.15"][0].severity == "UNKNOWN" &&
          result.vulnerabilities["lodash@4.17.15"][0].id == "GHSA-lodash-1" &&
          !result.warnings.empty(),
          "failed detail lookup still reports the vulnerability");

    // An id with strange characters is never put into a URL.
    gets = 0;
    OsvClient strange([](const std::string&, const std::string&) {
        return std::string(R"({"results":[{"vulns":[{"id":"../../x?y"}]}]})");
    }, fakeGet, "http://osv.test");
    result = strange.findVulnerabilities({{"a", "1.0.0"}});
    check(gets == 0 && result.vulnerabilities["a@1.0.0"][0].severity == "UNKNOWN",
          "unsafe ids are not requested");

    // Truncated results are reported.
    OsvClient paged([](const std::string&, const std::string&) {
        return std::string(R"({"results":[{"vulns":[],"next_page_token":"abc"}]})");
    }, fakeGet, "http://osv.test");
    result = paged.findVulnerabilities({{"a", "1.0.0"}});
    check(!result.warnings.empty(), "truncated results give a warning");


    // ---- report text ----
    AuditResult clean;
    std::string text = formatAuditReport(clean, 68);
    check(text.find("No known vulnerabilities found in 68 packages") != std::string::npos,
          "clean report");
    check(countVulnerabilities(clean) == 0, "zero vulnerabilities counted");

    AuditResult found;
    found.vulnerabilities["lodash@4.17.15"] = {
        {"GHSA-low", "minor", "LOW", ""},
        {"GHSA-high", "Prototype pollution\x1b[31m", "HIGH", "4.17.21"}};
    text = formatAuditReport(found, 3);
    check(countVulnerabilities(found) == 2, "counts vulnerabilities");
    check(text.find("lodash@4.17.15") != std::string::npos &&
          text.find("fix: upgrade to 4.17.21") != std::string::npos &&
          text.find("2 vulnerabilities in 1 package") != std::string::npos,
          "report lists package, fix and summary");
    check(text.find("GHSA-high") < text.find("GHSA-low"),
          "most severe is listed first");
    check(text.find('\x1b') == std::string::npos,
          "control characters are removed from service text");

    return failures == 0 ? 0 : 1;
}