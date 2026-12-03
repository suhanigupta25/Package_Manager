
#include <iostream>
#include <fstream>
#include <filesystem>
#include <string>
#include <exception>
#include "cli/CommandParser.h"
#include "installer/PackageInstaller.h"
#include "HttpClient.h"

namespace fs = std::filesystem;
/*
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
    
    else if(command == "install") {
        PackageInstaller installer;
        if(parsedCommand.arguments.size() == 0) {
            std::cerr << "Error: 'install' command requires at least one package name as an argument.\n";
            return 1;
        }
        for(int i = 0; i < parsedCommand.arguments.size(); i++) {
            std::cout << "Installing package: " << parsedCommand.arguments[i] << '\n';
        
            std::string packageName = parsedCommand.arguments[i];

            

            if (!installer.installPackage(packageName)) {
                std::cerr << "Package installation failed.\n";
                return 1;
            }

            std::cout << "Package meta-data installed successfully!\n";                
        }
        return 0; 
    }
        
    else{
        std::cerr << "Unknown command: " << command << '\n';
        return 1;
    }
}
*/
#include "utils/ArchiveExtractor.h"

int main() {
    ArchiveExtractor extractor;

    try {
        extractor.extract("express.tgz", "test_extracted/express");

        std::cout << "Extraction successful!" << std::endl;
    }
    catch (const std::exception& e) {
        std::cerr << "Extraction failed: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}