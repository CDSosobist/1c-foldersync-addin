#ifndef _UUID_UUID_H
#define _UUID_UUID_H

#include <cstdio>
#include <cstring>

typedef unsigned char uuid_t[16];

inline void uuid_clear(uuid_t uu) {
    std::memset(uu, 0, 16);
}

inline int uuid_compare(const uuid_t uu1, const uuid_t uu2) {
    return std::memcmp(uu1, uu2, 16);
}

inline int uuid_parse(const char *in, unsigned char *uu) {
    if (in == nullptr || uu == nullptr) {
        return -1;
    }
    unsigned int data[16];
    const int n = std::sscanf(in,
        "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x",
        &data[0], &data[1], &data[2],
        &data[3], &data[4], &data[5], &data[6],
        &data[7], &data[8], &data[9], &data[10]);
    if (n != 11) {
        return -1;
    }
    uu[0] = static_cast<unsigned char>((data[0] >> 24) & 0xFF);
    uu[1] = static_cast<unsigned char>((data[0] >> 16) & 0xFF);
    uu[2] = static_cast<unsigned char>((data[0] >> 8) & 0xFF);
    uu[3] = static_cast<unsigned char>(data[0] & 0xFF);
    uu[4] = static_cast<unsigned char>((data[1] >> 8) & 0xFF);
    uu[5] = static_cast<unsigned char>(data[1] & 0xFF);
    uu[6] = static_cast<unsigned char>((data[2] >> 8) & 0xFF);
    uu[7] = static_cast<unsigned char>(data[2] & 0xFF);
    for (int i = 0; i < 8; ++i) {
        uu[8 + i] = static_cast<unsigned char>(data[3 + i]);
    }
    return 0;
}

#endif
