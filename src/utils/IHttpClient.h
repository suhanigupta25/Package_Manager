
#pragma once

#include <string>
#include <nlohmann/json.hpp>

class IHttpClient {
public:
    virtual ~IHttpClient() = default;

    virtual nlohmann::json getJson(const std::string& url) = 0;

    virtual bool downloadFile(
        const std::string& url,
        const std::string& outputPath
    ) = 0;
};
