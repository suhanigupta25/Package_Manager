#include "CommandHandlers.h"

#include <filesystem>
#include <fstream>
#include <iostream>

int runInitCommand(const ParsedCommand& command) {
    if (!command.arguments.empty()) {
        std::cerr << "Error: 'init' command does not take any arguments.\n";
        return 1;
    }

    const std::filesystem::path manifest = "safepkg.json";

    if (std::filesystem::exists(manifest)) {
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

    if (!file) {
        std::cerr << "Error: Failed to write safepkg.json\n";
        return 1;
    }

    std::cout << "Initialized a new project!\n";
    return 0;
}