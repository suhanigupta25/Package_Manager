#include "HttpClient.h"

#include <cpr/cpr.h>
#include <stdexcept>
#include <fstream>
#include <cstdint>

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

namespace {

std::string checkedText(const cpr::Response& response) {
    if (response.error.code != cpr::ErrorCode::OK) {
        throw std::runtime_error(
            "HTTP request failed: " + response.error.message
        );
    }

    if (response.status_code < 200 || response.status_code >= 300) {
        throw std::runtime_error(
            "HTTP error: " + std::to_string(response.status_code)
        );
    }

    return response.text;
}

}

std::string HttpClient::getJson(const std::string& url) {
    return checkedText(cpr::Get(
        cpr::Url{url},
        cpr::Header{
            {"Accept", "application/json"},
            {"User-Agent", "safepkg/1.0"}
        },
        cpr::Timeout{15000}
    ));
}

std::string HttpClient::postJson(
    const std::string& url,
    const std::string& body
) {
    return checkedText(cpr::Post(
        cpr::Url{url},
        cpr::Body{body},
        cpr::Header{
            {"Content-Type", "application/json"},
            {"Accept", "application/json"},
            {"User-Agent", "safepkg/1.0"}
        },
        cpr::Timeout{30000}
    ));
}

bool HttpClient::downloadFile(
    const std::string& url,
    const std::string& outputPath
) {
    std::ofstream file(outputPath, std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Could not create file: " + outputPath);
    }

    cpr::Response response = cpr::Get(
        cpr::Url{url},
        cpr::Header{
            {"User-Agent", "safepkg/1.0"}
        },
        cpr::WriteCallback{
            [](std::string_view data, intptr_t userdata) -> bool {
                auto* output = reinterpret_cast<std::ofstream*>(userdata);

                output->write(data.data(),
                              static_cast<std::streamsize>(data.size()));

                return output->good();
            },
            reinterpret_cast<intptr_t>(&file)
        },
        cpr::Timeout{30000}
    );

    file.close();

    if (response.error.code != cpr::ErrorCode::OK) {
        throw std::runtime_error(
            "Download failed: " + response.error.message
        );
    }

    if (response.status_code < 200 || response.status_code >= 300) {
        throw std::runtime_error(
            "HTTP error: " + std::to_string(response.status_code)
        );
    }

    if (!file.good()) {
        throw std::runtime_error("Error writing downloaded file.");
    }

    return true;
}