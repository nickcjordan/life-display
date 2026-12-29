// The device's wall clock.
//
// The board has no battery-backed clock and makes no NTP request. Every API
// response carries the server's time, so the clock is set from that and then
// kept by counting milliseconds since. It is corrected on every fetch, which
// is at most an hour apart, so drift does not build up.
//
// This file uses only the C standard library so it can be unit-tested off
// the device (see test/test_refresh_policy).
#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>
#include <time.h>

namespace Clock {

struct State {
    bool known;
    time_t epoch;         // UTC seconds at the moment of the last sync
    uint32_t atMs;        // millis() at that moment
};

inline State& state() {
    static State s = {false, 0, 0};
    return s;
}

// Sets the clock. nowMs is millis() at the moment epochUtc was true.
inline void sync(time_t epochUtc, uint32_t nowMs) {
    State& s = state();
    s.known = true;
    s.epoch = epochUtc;
    s.atMs = nowMs;
}

// UTC seconds since 1970, or 0 if the clock has never been set. The 32-bit
// unsigned subtraction stays correct when millis() wraps around after about
// 49 days.
inline time_t now(uint32_t nowMs) {
    const State& s = state();
    if (!s.known) return 0;
    return s.epoch + (time_t)((uint32_t)(nowMs - s.atMs) / 1000U);
}

} // namespace Clock

#endif
