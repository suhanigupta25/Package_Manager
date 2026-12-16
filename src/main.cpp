
#include <iostream>
#include <string>

#include "cli/CommandParser.h"
#include "commands/CommandHandlers.h"

#ifndef SAFEPKG_VERSION
#define SAFEPKG_VERSION "0.1.0"
#endif

void printHelp() {
    std::cout
        << "SafePkg - A C++ Package Manager\n\n"
        << "Usage:\n"
        << "  safepkg <command> [arguments]\n\n"
        << "Commands:\n"
        << "  init                  Initialize a new project\n"
        << "  install [packages]    Install project dependencies\n"
        << "  uninstall <package>   Uninstall a package\n"
        << "  list                  List installed packages\n"
        << "  audit                 Check installed packages for vulnerabilities\n\n"
        << "Options:\n"
        << "  -h, --help            Display this help message\n"
        << "  -v, --version         Display version information\n\n"
        << "Examples:\n"
        << "  safepkg init\n"
        << "  safepkg install express\n"
        << "  safepkg install\n"
        << "  safepkg uninstall express\n"
        << "  safepkg list\n"
        << "  safepkg audit\n";
}

int main(int argc, char* argv[]) {
    ParsedCommand parsedCommand = CommandParser::parse(argc, argv);

    const std::string& command = parsedCommand.command;

    // Global options
    if (command == "--help" || command == "-h" ||
        command == "help") {
        printHelp();
        return 0;
    }

    if (command == "--version" || command == "-v") {
        std::cout << "SafePkg version "
                  << SAFEPKG_VERSION << '\n';
        return 0;
    }

    if (command.empty()) {
        std::cerr << "Error: No command provided. "
                  << "Use 'safepkg --help' for usage.\n";
        return 1;
    }

    if (command == "init") {
        return runInitCommand(parsedCommand);
    }
    else if (command == "list") {
        return runListCommand(parsedCommand);
    }
    else if (command == "audit") {
        return runAuditCommand(parsedCommand);
    }
    else if (command == "install") {
        return runInstallCommand(parsedCommand);
    }
    else if (command == "uninstall") {
        return runUninstallCommand(parsedCommand);
    }
    else {
        std::cerr << "Unknown command: " << command
                  << ". Use 'safepkg --help' for available commands.\n";
        return 1;
    }
}
