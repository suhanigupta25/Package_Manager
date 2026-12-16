
#pragma once

#include <string>
#include "IHttpClient.h"

class HttpClient : public IHttpClient {
public:
    HttpClient();

    std::string get(const std::string& url) override;

    std::string getJson(const std::string& url) override;

    std::string postJson(
        const std::string& url,
        const std::string& body
    );

    bool downloadFile(
        const std::string& url,
        const std::string& outputPath
    ) override;

    ~HttpClient();
};
