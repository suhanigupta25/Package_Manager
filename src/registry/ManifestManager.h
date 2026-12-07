#include <string>
#include <map>
#include <filesystem>

class ManifestManager {
public:
    explicit ManifestManager(
        const std::filesystem::path& manifestPath
    );

    std::map<std::string, std::string> readDependencies() const;

    void addDependency(
        const std::string& packageName,
        const std::string& resolvedVersion
    );

private:
    std::filesystem::path manifestPath;
};