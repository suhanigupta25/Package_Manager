

#include <iostream>
#include <fstream>
#include <filesystem>
#include <string>
#include <exception>
#include "cli/CommandParser.h"
#include "installer/PackageInstaller.h"
#include "HttpClient.h"
#include "DependencyResolver.h"
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    ParsedCommand parsedCommand = CommandParser::parse(argc, argv);

    if (parsedCommand.command == "") {
        std::cerr << "Error: No command provided. Use 'safepkg help'.\n";
        return 1;
    }

    std::string command = parsedCommand.command;

    if (command == "init") {
        if(parsedCommand.arguments.size() > 0) {
            std::cerr << "Error: 'init' command does not take any arguments.\n";
            return 1;
        }
        //manifest is the path of the json file where it is stred in computer
        fs::path manifest = "safepkg.json";

        if (fs::exists(manifest)) {
            std::cerr << "Error: Project already initialized.\n";
            return 1;
        }

        std::ofstream file(manifest);

        if (!file) {
            std::cerr << "Error: Could not create safepkg.json\n";
            return 1;
        }

        file << R"({
  "name": "my-project",
  "version": "1.0.0",
  "dependencies": {}
})" << '\n';

        file.close();

        std::cout << "Initialized a new project!\n";
        return 0;
    }
    
    
else if (command == "install") {

    DependencyResolver resolver;
    HttpClient httpClient;

    try {
        auto directDependencies =
            resolver.readDependencies("safepkg.json");

        if (directDependencies.empty()) {
            std::cout << "No dependencies found in safepkg.json\n";
            return 0;
        }

        DependencyResolver::MetadataProvider fetchMetadata =
            [&httpClient](const std::string& packageName) {

                std::string url =
                    "https://registry.npmjs.org/" + packageName;

                std::string response = httpClient.get(url);

                return nlohmann::json::parse(response);
            };

        auto resolvedPackages =
            resolver.resolve(directDependencies, fetchMetadata);

        PackageInstaller installer;
        installer.installResolvedPackages(resolvedPackages);

        std::cout << "\nDependency resolution successful!\n";
        std::cout << "Resolved packages:\n";

        for (const auto& package : resolvedPackages) {
            std::cout << package.first
                      << "@" << package.second << '\n';
        }

    }
    catch (const std::exception& e) {
        std::cerr << "Installation failed: "
                  << e.what() << '\n';
        return 1;
    }

    return 0;
}

        
    else{
        std::cerr << "Unknown command: " << command << '\n';
        return 1;
    }
}
