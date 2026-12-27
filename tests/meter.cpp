#include "../src/meter.h"
#include <cassert>
#include <cstdio>
int main() {
    for(int i=0;i<=240;i++) {
        auto p=Meter::pattern(i);
        for(int led=0;led<6;led++) {
            int on=0;
            for(int phase=0;phase<40;phase++) {
                int bits=Meter::pins(p,phase);
                assert(!(bits & ~0xfc));
                if(bits & (led==0 ? 128 : 2<<led)) ++on;
            }
            int expected=i-40*led;
            assert(on==(expected<0 ? 0 : expected>40 ? 40 : expected));
        }
        for(int pct=0;pct<=100;pct++) {
            int n=i, goal=(12*pct+2)/5;
            for(int t=0;t<20 && n!=goal;t++) {
                int next=Meter::advance(n,pct);
                assert(n<goal ? (n<next && next<=goal) : (goal<=next && next<n));
                n=next;
            }
            assert(n==goal);
        }
    }
    puts("All six duty cycles, pin masks and 24341 transitions passed.");
}
