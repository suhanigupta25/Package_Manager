#pragma once
#include <string>
#include <vector>

struct ParsedCommand {
    std::string command;
    std::vector<std::string> arguments;
};

class CommandParser {
    public:
        static ParsedCommand parse(int argc, char* argv[]);
};