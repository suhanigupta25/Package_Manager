#include <string>

class HttpClient {
public:
    HttpClient();
    std::string get(const std::string& url);
    bool downloadFile(
    const std::string& url,
    const std::string& outputPath
    );
    ~HttpClient();
};