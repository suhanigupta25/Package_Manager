#include "CommandParser.h"

ParsedCommand CommandParser::parse(int argc, char* argv[]) {
            ParsedCommand parsedCommand;

            if (argc < 2) {
                parsedCommand.command = "";
                return parsedCommand;
            }

            parsedCommand.command = argv[1];

            for (int i = 2; i < argc; ++i) {
                parsedCommand.arguments.push_back(argv[i]);
            }

            return parsedCommand;
}