#pragma once

#include "cli/CommandParser.h"

int runInitCommand(const ParsedCommand& command);
int runListCommand(const ParsedCommand& command);
int runAuditCommand(const ParsedCommand& command);
int runInstallCommand(const ParsedCommand& command);
int runUninstallCommand(const ParsedCommand& command);