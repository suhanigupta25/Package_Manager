#include <string>
#include <iostream>
#include <nlohmann/json.hpp>

class PackageInstaller{
    bool isValidPackageName(const std::string& packageName);
    public:
        void displayPackageMetadata(const nlohmann::json& data);
        bool installPackage(const std::string& packageName);
        void installVersion(const std::string& packageName, const std::string& packageVersion);
};