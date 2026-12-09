#include "AuditReport.h"

#include <algorithm>
#include <map>
#include <sstream>

namespace {

int severityRank(const std::string& severity) {
    if (severity == "CRITICAL") return 0;
    if (severity == "HIGH") return 1;
    if (severity == "MODERATE") return 2;
    if (severity == "LOW") return 3;
    return 4;   // UNKNOWN
}

// Text comes from a web service, so remove anything that could change how
// the terminal behaves, and keep each line short.
std::string clean(const std::string& text, size_t maxLength) {
    std::string result;

    for (unsigned char c : text) {
        result += (c < 0x20 || c == 0x7f) ? ' ' : static_cast<char>(c);
    }

    if (result.size() > maxLength) {
        result = result.substr(0, maxLength - 3) + "...";
    }

    return result;
}

std::string pad(const std::string& text, size_t width) {
    return text + std::string(text.size() < width ? width - text.size() : 1, ' ');
}

// "1 package", "2 packages"; the plural is given because
// "vulnerability" becomes "vulnerabilities", not "vulnerabilitys".
std::string plural(size_t count, const std::string& one, const std::string& many) {
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

}

size_t countVulnerabilities(const AuditResult& result) {
    size_t total = 0;

    for (const auto& entry : result.vulnerabilities) {
        total += entry.second.size();
    }

    return total;
}

std::string formatAuditReport(const AuditResult& result, size_t packageCount) {
    std::ostringstream out;

    if (result.vulnerabilities.empty()) {
        out << "No known vulnerabilities found in "
            << plural(packageCount, "package", "packages") << ".\n";
    }
    else {
        out << "\nVulnerabilities found:\n";

        std::map<std::string, size_t> perSeverity;

        // std::map keeps the packages in alphabetical order.
        for (const auto& entry : result.vulnerabilities) {
            std::vector<Vulnerability> vulns = entry.second;

            std::stable_sort(vulns.begin(), vulns.end(),
                [](const Vulnerability& a, const Vulnerability& b) {
                    return severityRank(a.severity) < severityRank(b.severity);
                });

            out << "\n" << clean(entry.first, 120) << "\n";

            for (const auto& vuln : vulns) {
                ++perSeverity[vuln.severity];

                out << "  " << pad(vuln.severity, 10)
                    << pad(clean(vuln.id, 40), 22)
                    << clean(vuln.summary, 80) << "\n";

                if (!vuln.fixedVersion.empty()) {
                    out << "  " << std::string(10, ' ')
                        << "fix: upgrade to " << clean(vuln.fixedVersion, 40)
                        << "\n";
                }
            }
        }

        out << "\nSummary: "
            << plural(countVulnerabilities(result), "vulnerability", "vulnerabilities")
            << " in " << plural(result.vulnerabilities.size(), "package", "packages")
            << " (" << plural(packageCount, "package", "packages") << " checked)\n";

        for (const char* level : {"CRITICAL", "HIGH", "MODERATE", "LOW", "UNKNOWN"}) {
            if (perSeverity.count(level)) {
                out << "  " << pad(level, 10) << perSeverity[level] << "\n";
            }
        }
    }

    if (!result.warnings.empty()) {
        out << "\nWarnings:\n";
        for (const auto& warning : result.warnings) {
            out << "  - " << clean(warning, 160) << "\n";
        }
    }

    return out.str();
}