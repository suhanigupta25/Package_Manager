#include "HttpClient.h"

#include <cpr/cpr.h>
#include <stdexcept>

HttpClient::HttpClient() = default;

HttpClient::~HttpClient() = default;

std::string HttpClient::get(const std::string& url) {

    // Send GET request to the given URL
    cpr::Response response = cpr::Get(
        cpr::Url{url},
        cpr::Header{
            {"Accept", "application/vnd.npm.install-v1+json"},
            {"User-Agent", "safepkg/1.0"}
        },
        cpr::Timeout{10000}
    );

    // Check network-level errors
    if (response.error.code != cpr::ErrorCode::OK) {
        throw std::runtime_error(
            "HTTP request failed: " + response.error.message
        );
    }

    // Check HTTP status code
    if (response.status_code < 200 || response.status_code >= 300) {
        throw std::runtime_error(
            "HTTP error: " + std::to_string(response.status_code)
        );
    }

    return response.text;
}