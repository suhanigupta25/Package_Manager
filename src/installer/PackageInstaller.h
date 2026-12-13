#pragma once

#include <map>
#include <string>
#include <vector>

#include "InstallTransaction.h"

class PackageInstaller {
private:
    // Downloads one package and extracts it into the transaction's
    // staging folder. Throws if anything is wrong with it.
    void stageOne(
        const std::string& packageName,
        const std::string& packageVersion,
        InstallTransaction& transaction
    );

    bool isInstalledAtVersion(
        const std::string& packageName,
        const std::string& packageVersion
    );

public:
    // Stage every package that is not already installed at the wanted
    // version. node_modules is not changed. Returns the staged names;
    // throws on the first failure.
    std::vector<std::string> stagePackages(
        const std::map<std::string, std::string>& packages,
        InstallTransaction& transaction
    );

    // Stage and commit in one step, for callers that change nothing else.
    bool installResolvedPackages(
        const std::map<std::string, std::string>& packages
    );
};