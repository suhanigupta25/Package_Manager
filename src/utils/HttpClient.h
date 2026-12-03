#include <string>

class HttpClient {
public:
    HttpClient();
    std::string get(const std::string& url);
    ~HttpClient();
};