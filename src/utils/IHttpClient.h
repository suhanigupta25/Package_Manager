
#pragma once

#include <string>

class IHttpClient {
public:
    virtual ~IHttpClient() = default;

    virtual std::string get(const std::string& url) = 0;
    virtual std::string getJson(const std::string& url) = 0;

    virtual bool downloadFile(
        const std::string& url,
        const std::string& outputPath
    ) = 0;
};
