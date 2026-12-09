#include <string>

class HttpClient {
public:
    HttpClient();
    std::string get(const std::string& url);

    std::string getJson(const std::string& url);
    std::string postJson(const std::string& url, const std::string& body);

    bool downloadFile(
    const std::string& url,
    const std::string& outputPath
    );
    ~HttpClient();
};