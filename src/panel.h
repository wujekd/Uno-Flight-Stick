#pragma once
#include <Arduino.h>
#include "meter.h"
#include <util/atomic.h>

constexpr byte button=8, gearButton=9, auxButton=A3;
void setupPanelPins() {
    pinMode(button,INPUT_PULLUP);
    pinMode(gearButton,INPUT_PULLUP);
    pinMode(auxButton,INPUT_PULLUP);
    for(byte pin : Meter::leds) pinMode(pin,OUTPUT);
}

static byte level;
static volatile Meter::Pattern pending;

void setMeter(byte newLevel) {
    level=newLevel;
    const auto p=Meter::pattern(level);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        pending.full=p.full;
        pending.edge=p.edge;
        pending.duty=p.duty;
    }
}

// Timer1 CTC at 16 kHz. Latch all outputs together at each 400 Hz boundary.
// Leave UART pins D0/D1 unchanged.
ISR(TIMER1_COMPA_vect) {
    static byte phase;
    static Meter::Pattern active;
    if(!phase) {
        active.full=pending.full;
        active.edge=pending.edge;
        active.duty=pending.duty;
    }
    PORTD=(PORTD & ~Meter::mask) | Meter::pins(active,phase);
    if(++phase==Meter::steps) phase=0;
}

void startMeter() {
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TCCR1B=0;
        TCCR1A=0;
        TCNT1=0;
        OCR1A=F_CPU/(400UL*Meter::steps)-1;
        TIFR1=_BV(OCF1A);
        TIMSK1=_BV(OCIE1A);
        TCCR1B=_BV(WGM12) | _BV(CS10);
    }
}
