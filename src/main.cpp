
#include <iostream>
#include <string>

#include "cli/CommandParser.h"
#include "commands/CommandHandlers.h"

int main(int argc, char* argv[]) {
    ParsedCommand parsedCommand = CommandParser::parse(argc, argv);

    if (parsedCommand.command.empty()) {
        std::cerr << "Error: No command provided. Use 'safepkg help'.\n";
        return 1;
    }

    const std::string& command = parsedCommand.command;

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
        std::cerr << "Unknown command: " << command << '\n';
        return 1;
    }
}
