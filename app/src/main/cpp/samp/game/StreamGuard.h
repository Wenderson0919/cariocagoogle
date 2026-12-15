#pragma once
#include <cstdint>
static bool icValidStreamRequest(uint32_t pos, uint32_t sectors, bool handleAvailable) {
    if ((pos >> 24) >= 32 || !handleAvailable || sectors == 0) return false;
    return uint64_t(pos & 0x00ffffffu) + uint64_t(sectors) <= 0x01000000ull;
}
static bool icValidStreamSelection(int id, int firstSentinel, uint32_t size, unsigned imgId, unsigned imgCapacity) {
    return id >= 0 && id < firstSentinel && size != 0 && imgId < imgCapacity;
}
