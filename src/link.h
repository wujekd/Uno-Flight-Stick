#pragma once
#include <stdint.h>
#include <string.h>

#define STICK_SYNC 0xa6 // Packed XYZ format. Reject legacy XY packets.

// Both directions use sync, five little-endian payload bytes and CRC-8/ATM.
static inline uint8_t checksum(const uint8_t *p) {
    uint8_t c=0;
    for (uint8_t i=0;i<6;i++) {
        c ^= p[i];
        for (uint8_t j=0;j<8;j++) c = (c<<1) ^ ((c&128) ? 7 : 0);
    }
    return c;
}
typedef struct { uint8_t data[7], used; } Reader;
static inline uint8_t acceptByte(Reader *r, uint8_t sync, uint8_t b) {
    if (!r->used && b!=sync) return 0;
    r->data[r->used++]=b;
    if (r->used<7) return 0;
    r->used=0;
    if (checksum(r->data)==b) return 1;
    for (uint8_t i=1;i<7;i++) if (r->data[i]==sync) {
        r->used=7-i;
        memmove(r->data,r->data+i,r->used);
        break;
    }
    return 0;
}
