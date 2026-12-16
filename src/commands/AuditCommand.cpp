
#include "CommandHandlers.h"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "HttpClient.h"
#include "security/AuditReport.h"
#include "security/InstalledPackages.h"
#include "security/OsvClient.h"

int runAuditCommand(const ParsedCommand& command) {
    if (!command.arguments.empty()) {
        std::cerr << "Usage: safepkg audit\n";
        return 1;
    }

    try {
        std::vector<InstalledPackage> packages =
            readInstalledPackages("node_modules");

        if (packages.empty()) {
            std::cout << "No packages installed.\n";
            return 0;
        }

        std::cout << "Auditing " << packages.size()
                  << " installed packages...\n";

        // SAFEPKG_OSV_URL lets tests point the command at a local server.
        const char* override = std::getenv("SAFEPKG_OSV_URL");
        std::string baseUrl =
            override ? override : "https://api.osv.dev";

        HttpClient httpClient;

        OsvClient osv(
            [&httpClient](const std::string& url,
                          const std::string& body) {
                return httpClient.postJson(url, body);
            },
            [&httpClient](const std::string& url) {
                return httpClient.getJson(url);
            },
            baseUrl
        );

        AuditResult result = osv.findVulnerabilities(packages);

        std::cout << formatAuditReport(result, packages.size());

        return countVulnerabilities(result) > 0 ? 1 : 0;
    }
    catch (const std::exception& e) {
        std::cerr << "Audit failed: " << e.what() << '\n';
        return 2;
    }
}
