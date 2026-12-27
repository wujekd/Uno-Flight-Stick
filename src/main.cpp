#include <Arduino.h>
#include <SPI.h>
#include "link.h"
#include "controls.h"
#include "panel.h"

constexpr byte cs=10;
constexpr int centreX=512, centreY=512, dead=32;
constexpr bool reverseX=false, reverseY=false;
constexpr byte rotation=1; // clockwise quarter turns, 0..3
constexpr bool mirror=false;
static Reader incoming;
static uint32_t lastData;
static bool live;
static byte targetPct;
void matrix(byte reg, byte data) {
    digitalWrite(cs,LOW);
    SPI.transfer(reg);
    SPI.transfer(data);
    digitalWrite(cs,HIGH);
}
void show(const byte *rows, byte throttle) {
    for (byte i=0;i<8;i++) matrix(i+1,rows[i]);
    targetPct=throttle;
}
void blank() {
    const byte off[8]={};
    show(off,0);
    setMeter(0);
}
void setup() {
    setupPanelPins();
    pinMode(cs,OUTPUT);
    digitalWrite(cs,HIGH);
    SPI.begin();
    SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE0));
    matrix(15,0); matrix(12,0); matrix(9,0); matrix(11,7); matrix(10,1);
    blank(); matrix(12,1);
    startMeter();
    Serial.begin(115200);
}

// Invert only the pitch offset for the mounted matrix. In screen space
// y increases downwards. Sample once along the longer axis to keep the line one LED thick.
void display(int16_t bank, int16_t pitch, byte throttle) {
    byte rows[8]={};
    float a=bank*(PI/1800.0f);
    float s=sin(a), c=cos(a), offset=-constrain(pitch,-150,150)/50.0f;
    const bool steep=fabs(s)>fabs(c);
    // Pick the upper middle row at level. Break half-pixel ties consistently.
    for(byte i=0;i<8;i++) {
        const float delta=i-3.5f;
        const float cross=steep ? (delta*c+offset)/s : (delta*s-offset)/c;
        const int j=int(floor(4.0f+cross-0.00001f));
        if(j<0 || j>7) continue;
        const byte x=steep ? j : i, y=steep ? i : j;
        byte u=mirror?7-x:x, v=y;
        for(byte k=0;k<rotation;k++) { byte t=u; u=7-v; v=t; }
        rows[v] |= 0x80>>u;
    }
    show(rows,throttle);
}
uint16_t axis(int raw,int center,bool reverse) {
    int value=512;
    if(raw<center-dead) value=map(raw,0,center-dead,0,512);
    if(raw>center+dead) value=map(raw,center+dead,1023,512,1023);
    return reverse ? 1023-value : value;
}
void loop() {
    uint32_t now=millis();
    while(Serial.available()) {
        if(!acceptByte(&incoming,0x5a,Serial.read())) continue;
        int16_t bank,pitch;
        memcpy(&bank,incoming.data+1,2);
        memcpy(&pitch,incoming.data+3,2);
        byte pct=incoming.data[5];
        if(pct>100 || bank < -1800 || bank>1800 || pitch < -900 || pitch>900) continue;
        display(bank,pitch,pct);
        live=true;
        lastData=now;
    }
    if(live && now-lastData>1000) {blank(); live=false;}
    static uint32_t lastSend;
    if(now-lastSend<10) return;
    lastSend=now;
    if(level!=Meter::target(targetPct)) setMeter(Meter::advance(level,targetPct));
    static Button first, second, third;
    static Lever lever;
    uint16_t x=axis(analogRead(A0),centreX,reverseX);
    uint16_t y=axis(analogRead(A1),centreY,reverseY);
    uint16_t z=lever.sample(analogRead(A2));
    const Axes axes=flightAxes(x,y,z);
    byte packet[7]={STICK_SYNC};
    packControls(packet+1,axes.x,axes.y,axes.z,first.sample(!digitalRead(button)),
                 second.sample(!digitalRead(gearButton)), third.sample(!digitalRead(auxButton)));
    packet[6]=checksum(packet);
    Serial.write(packet,sizeof packet);
}
