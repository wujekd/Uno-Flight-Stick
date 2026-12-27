#pragma once
#include <stdint.h>

namespace Meter {
constexpr uint8_t leds[]={7,2,3,4,5,6}; // bottom to top on PORTD
constexpr uint8_t mask=0xfc;
constexpr uint8_t steps=40;
constexpr uint8_t maximum=steps*sizeof(leds);
inline uint8_t target(uint8_t percent) {
    return (uint16_t(percent)*maximum+50)/100;
}

// Ramp toward current telemetry every 10 ms. Always settle exactly.
inline uint8_t advance(uint8_t level, uint8_t percent) {
    int delta=int(target(percent))-level;
    return level+(delta>0 ? (delta+3)/4 : (delta-3)/4);
}

struct Pattern {
    uint8_t full, edge, duty;
};
inline Pattern pattern(uint8_t level) {
    uint8_t full=0;
    for(uint8_t pin : leds) {
        uint8_t bit=1U<<pin;
        if(level<steps) return {full,bit,level};
        full|=bit;
        level-=steps;
    }
    return {full,0,0};
}
inline uint8_t pins(const Pattern &p, uint8_t phase) {
    return p.full | (phase<p.duty ? p.edge : 0);
}
}
