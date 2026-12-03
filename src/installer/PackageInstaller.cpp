#include <string>
#include <iostream>
#include "PackageInstaller.h"
#include <HttpClient.h>

HttpClient client;

bool PackageInstaller::isValidPackageName(const std::string& packageName) {
    
    if (packageName.empty()) {
        std::cerr << "Error: Package name cannot be empty." << std::endl;
        return false;
    }

    for (char c : packageName) {
        if (!std::isalnum(c) && c != '-') {
            std::cerr << "Error: Invalid character '" << c << "' in package name." << std::endl;
            return false;
        }
        
    }

    return true; 
}
void PackageInstaller::installVersion(const std::string& packageName, const std::string& packageVersion) {
    std::cout << "Installing package: " << packageName << " with version: " << packageVersion << std::endl;
    

    std::string url= "https://registry.npmjs.org/" + packageName + "/" + packageVersion;
    std::string response = client.get(url);
}

bool PackageInstaller::installPackage(const std::string& input) {
    std::string packageName;
    std::string packageVersion;

    size_t pos = input.find('@');

    if (pos == std::string::npos) {
        packageName = input;
    }
    else {
        packageName = input.substr(0, pos);
        packageVersion = input.substr(pos + 1);
    }

    if (!isValidPackageName(packageName)) {
        return false;
    }

    if (!packageVersion.empty()) {
        installVersion(packageName, packageVersion);
    }
    else {
        std::string url = "https://registry.npmjs.org/" + packageName;
        std::string response = client.get(url);
        std::cout << "Fetching latest version: " << packageName << std::endl;
    }

    return true;
}
