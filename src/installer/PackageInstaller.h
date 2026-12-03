#include <string>
#include <iostream>
class PackageInstaller{
    bool isValidPackageName(const std::string& packageName);
    public:
        bool installPackage(const std::string& packageName);
        void installVersion(const std::string& packageName, const std::string& packageVersion);
};