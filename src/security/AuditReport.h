#pragma once

#include "OsvClient.h"

#include <cstddef>
#include <string>

// Number of vulnerabilities in the result.
size_t countVulnerabilities(const AuditResult& result);

// The text that `safepkg audit` prints.
std::string formatAuditReport(
    const AuditResult& result,
    size_t packageCount
);