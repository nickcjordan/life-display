// Stand-in for the ESP32 HTTP client. A GET for ".../weather" returns the
// contents of weather.json from the fixture folder, and so on. A path that
// serves bytes, such as ".../weather/scene", returns scene.bin.
#ifndef SIM_HTTPCLIENT_H
#define SIM_HTTPCLIENT_H

#include "Arduino.h"
#include <fstream>
#include <sstream>

#define HTTP_CODE_OK 200

namespace sim {
inline std::string fixtureDir = ".";
}

class HTTPClient {
public:
    void begin(const String& url) {
        std::string u = url.c_str();
        size_t slash = u.find_last_of('/');
        name_ = slash == std::string::npos ? u : u.substr(slash + 1);
    }
    void setTimeout(int) {}
    void addHeader(const char*, const char*) {}
    int GET() {
        std::ifstream in(sim::fixtureDir + "/" + name_ + ".json", std::ios::binary);
        if (!in) in.open(sim::fixtureDir + "/" + name_ + ".bin", std::ios::binary);
        if (!in) return 404;
        std::ostringstream body;
        body << in.rdbuf();
        body_ = body.str();
        return HTTP_CODE_OK;
    }
    String getString() { return String(body_); }
    int writeToStream(Stream* out) {
        return (int)out->write((const uint8_t*)body_.data(), body_.size());
    }
    void end() {}

private:
    std::string name_;
    std::string body_;
};

#endif
