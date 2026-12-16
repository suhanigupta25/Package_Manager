
#include <iostream>
#include <string>

#include "cli/CommandParser.h"
#include "commands/CommandHandlers.h"

#ifndef SAFEPKG_VERSION
#define SAFEPKG_VERSION "0.1.0"
#endif


void printHelp() {
    std::cout
        << "SafePkg v" << SAFEPKG_VERSION << "\n"
        << "A lightweight package manager written in C++17\n\n"

        << "USAGE\n"
        << "  safepkg <command> [arguments]\n\n"

        << "COMMANDS\n"
        << "  init                    Initialize a project manifest\n"
        << "  install [package]       Install a package or project dependencies\n"
        << "  uninstall <package>     Uninstall a package\n"
        << "  list                    List installed packages\n"
        << "  audit                   Check installed packages for vulnerabilities\n\n"

        << "INSTALL EXAMPLES\n"
        << "  safepkg install express\n"
        << "  safepkg install express@^5.0.0\n"
        << "  safepkg install\n\n"

        << "OTHER EXAMPLES\n"
        << "  safepkg init\n"
        << "  safepkg list\n"
        << "  safepkg audit\n"
        << "  safepkg uninstall express\n\n"

        << "OPTIONS\n"
        << "  -h, --help              Show this help message\n"
        << "  -v, --version           Show version information\n\n"

        << "NOTES\n"
        << "  - Run commands from your project directory.\n"
        << "  - 'install' without arguments uses the project lockfile\n"
        << "    when one is available.\n"
        << "  - SafePkg uses a flat node_modules layout.\n\n"

        << "For more information, visit:\n"
        << "  https://github.com/suhanigupta25/Package_Manager\n";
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
