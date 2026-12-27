#pragma once
#include <stdint.h>

struct Button {
    uint8_t history = 0;
    bool pressed = false;
    bool sample(bool down) {
        history = ((history << 1) | down) & 3;
        if (history == 0 || history == 3) pressed = down;
        return pressed;
    }
};

struct Lever {
    int value = -1;
    int sample(int raw) {
        // Ignore small ADC fluctuations but always reach both end stops.
        if (raw <= 3) value = 0;
        else if (raw >= 1020) value = 1023;
        else if (value < 0 || raw > value + 2 || raw < value - 2) value = raw;
        return value;
    }
};

struct Axes { uint16_t x, y, z; };

// Move the cable edge clockwise from left to top. HID positive Y is down.
inline Axes flightAxes(uint16_t a0, uint16_t a1, uint16_t throttle) {
    return {uint16_t(a1==512 ? 512 : 1023-a1), a0, uint16_t(1023-throttle)};
}

// Match StickReport. Three 10-bit axes, two padding bits, then buttons.
inline void packControls(uint8_t *p, uint16_t x, uint16_t y, uint16_t z,
                         bool first, bool second, bool third) {
    p[0] = x;
    p[1] = (x >> 8) | (y << 2);
    p[2] = (y >> 6) | (z << 4);
    p[3] = z >> 4;
    p[4] = first | (second << 1) | (third << 2);
}
