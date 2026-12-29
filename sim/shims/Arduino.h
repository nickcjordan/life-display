// Stand-in for the Arduino core, so the firmware's view code compiles on a
// computer. Only what the views and Adafruit GFX use is here.
#ifndef SIM_ARDUINO_H
#define SIM_ARDUINO_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <string>

using std::isinf;
using std::isnan;
using std::max;
using std::min;

#define PROGMEM
#define PSTR(s) (s)
#define F(s) (s)
#define pgm_read_byte(addr) (*(const unsigned char*)(addr))
#define pgm_read_word(addr) (*(const unsigned short*)(addr))
#define pgm_read_dword(addr) (*(const uint32_t*)(addr))

#define PI 3.1415926535897932384626433832795
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)

#ifdef _MSC_VER
#define __builtin_bswap16 _byteswap_ushort
#endif

class __FlashStringHelper;
typedef bool boolean;
typedef uint8_t byte;

// The Microsoft C runtime spells these differently.
#ifdef _WIN32
inline int setenv(const char* name, const char* value, int) { return _putenv_s(name, value); }
inline struct tm* localtime_r(const time_t* t, struct tm* out) { return localtime_s(out, t) == 0 ? out : nullptr; }
#endif

inline unsigned long millis() {
    using namespace std::chrono;
    static const steady_clock::time_point start = steady_clock::now();
    return (unsigned long)duration_cast<milliseconds>(steady_clock::now() - start).count();
}
inline void delay(unsigned long) {}

// Arduino's String, with the same semantics for the operations the views use.
class String {
public:
    String() {}
    String(const char* s) : s_(s ? s : "") {}
    String(const std::string& s) : s_(s) {}
    String(char c) : s_(1, c) {}
    String(int v) : s_(std::to_string(v)) {}
    String(unsigned int v) : s_(std::to_string(v)) {}
    String(long v) : s_(std::to_string(v)) {}
    String(unsigned long v) : s_(std::to_string(v)) {}
    String(double v, unsigned int decimals = 2) {
        char buf[48];
        snprintf(buf, sizeof(buf), "%.*f", (int)decimals, v);
        s_ = buf;
    }

    String& operator=(const char* s) { s_ = s ? s : ""; return *this; }

    const char* c_str() const { return s_.c_str(); }
    unsigned int length() const { return (unsigned int)s_.size(); }
    bool isEmpty() const { return s_.empty(); }

    bool concat(const char* s) { if (s) s_ += s; return true; }
    bool concat(const String& o) { s_ += o.s_; return true; }
    String& operator+=(const String& o) { s_ += o.s_; return *this; }
    String& operator+=(const char* s) { concat(s); return *this; }
    String& operator+=(char c) { s_ += c; return *this; }

    char charAt(unsigned int i) const { return i < s_.size() ? s_[i] : 0; }
    char operator[](unsigned int i) const { return charAt(i); }

    int indexOf(char c, unsigned int from = 0) const { return pos(s_.find(c, from)); }
    int indexOf(const String& o, unsigned int from = 0) const { return pos(s_.find(o.s_, from)); }
    int lastIndexOf(char c) const { return pos(s_.rfind(c)); }
    int lastIndexOf(const String& o) const { return pos(s_.rfind(o.s_)); }

    String substring(unsigned int left) const { return substring(left, length()); }
    String substring(unsigned int left, unsigned int right) const {
        if (left > right) std::swap(left, right);
        if (left >= length()) return String();
        if (right > length()) right = length();
        return String(s_.substr(left, right - left));
    }

    bool startsWith(const String& o) const { return s_.compare(0, o.s_.size(), o.s_) == 0; }
    bool endsWith(const String& o) const {
        return s_.size() >= o.s_.size() && s_.compare(s_.size() - o.s_.size(), o.s_.size(), o.s_) == 0;
    }
    bool equals(const String& o) const { return s_ == o.s_; }

    void trim() {
        const char* ws = " \t\n\v\f\r";
        size_t first = s_.find_first_not_of(ws);
        if (first == std::string::npos) { s_.clear(); return; }
        s_ = s_.substr(first, s_.find_last_not_of(ws) - first + 1);
    }
    void toUpperCase() { for (char& c : s_) c = (char)toupper((unsigned char)c); }
    void toLowerCase() { for (char& c : s_) c = (char)tolower((unsigned char)c); }
    void replace(const String& from, const String& to) {
        if (from.s_.empty()) return;
        for (size_t at = 0; (at = s_.find(from.s_, at)) != std::string::npos; at += to.s_.size()) {
            s_.replace(at, from.s_.size(), to.s_);
        }
    }

    long toInt() const { return atol(s_.c_str()); }
    float toFloat() const { return (float)atof(s_.c_str()); }

    friend bool operator==(const String& a, const String& b) { return a.s_ == b.s_; }
    friend bool operator==(const String& a, const char* b) { return a.s_ == (b ? b : ""); }
    friend bool operator!=(const String& a, const String& b) { return a.s_ != b.s_; }
    friend bool operator!=(const String& a, const char* b) { return !(a == b); }
    friend bool operator<(const String& a, const String& b) { return a.s_ < b.s_; }
    friend String operator+(const String& a, const String& b) { return String(a.s_ + b.s_); }
    friend String operator+(const String& a, const char* b) { return String(a.s_ + (b ? b : "")); }
    friend String operator+(const char* a, const String& b) { return String(std::string(a ? a : "") + b.s_); }
    friend String operator+(const String& a, char b) { return String(a.s_ + b); }
    friend String operator+(const String& a, int b) { return String(a.s_ + std::to_string(b)); }

private:
    static int pos(size_t p) { return p == std::string::npos ? -1 : (int)p; }
    std::string s_;
};

#include "Print.h"

// Serial output goes to the terminal.
class SimSerial : public Print {
public:
    using Print::write;
    size_t write(uint8_t c) override {
        if (c != '\r') fputc(c, stdout);
        return 1;
    }
    void begin(unsigned long) {}
};
inline SimSerial Serial;

#endif
