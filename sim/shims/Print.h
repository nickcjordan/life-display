// Stand-in for the Arduino core's Print class. Number formatting follows the
// ESP32 core's Print.cpp so text drawn on screen matches the device.
#ifndef SIM_PRINT_H
#define SIM_PRINT_H

#include "Arduino.h"

class Print {
public:
    virtual ~Print() {}
    virtual size_t write(uint8_t c) = 0;
    virtual size_t write(const uint8_t* buffer, size_t size) {
        size_t n = 0;
        while (size--) n += write(*buffer++);
        return n;
    }
    size_t write(const char* s) { return s ? write((const uint8_t*)s, strlen(s)) : 0; }

    size_t print(const String& s) { return write(s.c_str()); }
    size_t print(const char* s) { return write(s); }
    size_t print(char c) { return write((uint8_t)c); }
    size_t print(unsigned char v, int base = 10) { return print((unsigned long)v, base); }
    size_t print(int v, int base = 10) { return print((long)v, base); }
    size_t print(unsigned int v, int base = 10) { return print((unsigned long)v, base); }
    size_t print(long v, int base = 10) {
        if (base == 10 && v < 0) return print('-') + printNumber((unsigned long)(-v), 10);
        return printNumber((unsigned long)v, base);
    }
    size_t print(unsigned long v, int base = 10) { return printNumber(v, base); }
    size_t print(double v, int digits = 2) { return printFloat(v, (uint8_t)digits); }

    size_t println() { return print("\r\n"); }
    template <typename T> size_t println(const T& v) { return print(v) + println(); }
    template <typename T> size_t println(const T& v, int arg) { return print(v, arg) + println(); }

private:
    size_t printNumber(unsigned long n, int base) {
        char buf[8 * sizeof(n) + 1];
        char* str = &buf[sizeof(buf) - 1];
        *str = '\0';
        if (base < 2) base = 10;
        do {
            char c = (char)(n % base);
            n /= base;
            *--str = c < 10 ? c + '0' : c + 'A' - 10;
        } while (n);
        return write(str);
    }

    size_t printFloat(double number, uint8_t digits) {
        size_t n = 0;
        if (isnan(number)) return print("nan");
        if (isinf(number)) return print("inf");
        if (number > 4294967040.0 || number < -4294967040.0) return print("ovf");
        if (number < 0.0) {
            n += print('-');
            number = -number;
        }
        double rounding = 0.5;
        for (uint8_t i = 0; i < digits; ++i) rounding /= 10.0;
        number += rounding;
        unsigned long intPart = (unsigned long)number;
        double remainder = number - (double)intPart;
        n += print(intPart);
        if (digits > 0) n += print(".");
        while (digits-- > 0) {
            remainder *= 10.0;
            int toPrint = int(remainder);
            n += print(toPrint);
            remainder -= toPrint;
        }
        return n;
    }
};

// Stand-in for the Arduino core's Stream class.
class Stream : public Print {
public:
    using Print::write;
    virtual int available() = 0;
    virtual int read() = 0;
    virtual int peek() = 0;
};

#endif
