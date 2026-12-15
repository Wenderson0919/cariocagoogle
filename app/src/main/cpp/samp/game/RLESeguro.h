#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

// Algoritmo do único chamador observado em libGTASA desta base: destino tem
// tamanho arredondado para cima pelo segmento; a entrada é um bloco lido inteiro.
enum class IcRleResult { OK, INVALIDO, ENTRADA_CURTA, DESTINO_CURTO };
static IcRleResult icRleDecode(uint8_t* dest, size_t destSize, const uint8_t* src,
                               size_t srcSize, size_t segment, uint32_t escape) {
    if (!dest || !src || !segment || (segment & (segment - 1)))
        return IcRleResult::INVALIDO;
    if (destSize == 0) return IcRleResult::OK;
    // O chamador calcula o buffer usando aritmética de 32 bits e depois
    // arredonda para 4/8. Rejeitar overflow também nessa aritmética.
    if (segment > UINT32_MAX - 7 || destSize > UINT32_MAX - 7 - (segment - 1))
        return IcRleResult::INVALIDO;
    const size_t capacity = (destSize + segment - 1) & ~(segment - 1);
    size_t di=0, si=0;
    while (di < destSize) {
        if (si >= srcSize) {
            // Alguns mipmaps de 2 bytes do CL1 são omitidos no final do bloco.
            if (si == srcSize && di != 0 && destSize - di < segment) {
                std::memset(dest + di, 0, destSize - di);
                return IcRleResult::OK;
            }
            return IcRleResult::ENTRADA_CURTA;
        }
        if (src[si] == escape) {
            if (srcSize - si < 2 || segment > srcSize - si - 2) return IcRleResult::ENTRADA_CURTA;
            const size_t count = src[si+1];
            if (count > (capacity - di) / segment) return IcRleResult::DESTINO_CURTO;
            for (size_t n=0; n<count; ++n) { std::memcpy(dest+di, src+si+2, segment); di += segment; }
            si += 2 + segment;
        } else {
            if (segment > srcSize - si) return IcRleResult::ENTRADA_CURTA;
            if (segment > capacity - di) return IcRleResult::DESTINO_CURTO;
            std::memcpy(dest+di, src+si, segment);
            di += segment; si += segment;
        }
    }
    return IcRleResult::OK;
}
