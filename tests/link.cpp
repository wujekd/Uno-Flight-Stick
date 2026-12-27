#include <initializer_list>
#include "../src/link.h"
#include <cassert>
#include "../src/controls.h"
#include <cstdio>

int main() {
    auto center=flightAxes(512,512,0);
    assert(center.x==512 && center.y==512 && center.z==1023);
    assert(flightAxes(512,512,1023).z==0);
    assert(flightAxes(512,0,512).x==1023);
    assert(flightAxes(512,1023,512).x==0);
    assert(flightAxes(0,512,512).y==0);
    assert(flightAxes(1023,512,512).y==1023);
    for(int z=0;z<=1023;z++) assert(flightAxes(512,512,z).z==1023-z);
    Button button;
    assert(!button.sample(true) && !button.sample(false));
    assert(!button.sample(true) && button.sample(true) && button.sample(true));
    assert(button.sample(false) && !button.sample(false));
    Lever lever;
    assert(lever.sample(512)==512 && lever.sample(514)==512);
    assert(lever.sample(3)==0 && lever.sample(1020)==1023);
    for (unsigned i=0;i<1024;i++) for(unsigned b=0;b<8;b++) {
        uint8_t p[5];
        unsigned y=1023-i, z=(i*37)%1024;
        packControls(p,i,y,z,b&1,b&2,b&4);
        unsigned bits=p[0] | (p[1]<<8) | (p[2]<<16) | (p[3]<<24);
        assert((bits&1023)==i && ((bits>>10)&1023)==y && (bits>>20)==z);
        assert(p[4]==b);
    }
    Reader reader{};
    for(int sync : {0x5a,STICK_SYNC}) {
        for(int i=0;i<256;i++) {
            uint8_t bytes[]={uint8_t(sync),uint8_t(i),0x5a,STICK_SYNC,0,1,0};
            bytes[6]=checksum(bytes);
            for(int j=0;j<7;j++) assert(acceptByte(&reader,sync,bytes[j])==(j==6));
            assert(!memcmp(reader.data,bytes,7));
            bytes[6]^=1;
            for(auto b:bytes) assert(!acceptByte(&reader,sync,b));
            for(int j=0;j<7;j++) acceptByte(&reader,sync,0);
            assert(reader.used==0);
        }
    }
    puts("512 frames and CRC rejection checks passed.");
}
