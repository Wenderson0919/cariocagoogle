#pragma once
#include <array>
#include <cstdint>
namespace imperio {
struct SlotArma { std::uint32_t tipo=0, total=0; };
// Espelha os critérios de WeaponCycle da referência: slot 0 é mão vazia;
// itens 1..15 não exigem munição; demais exigem total > 0. Os slots são
// percorridos em ordem circular. Entrada deve ser snapshot do jogador local.
inline int proximoSlotArma(int atual,const std::array<SlotArma,13>& slots) {
    if(atual<0 || atual>=13)return -1;
    for(int passo=1;passo<=13;++passo) {
        int slot=(atual+passo)%13;
        if(slot==0)return 0;
        auto w=slots[slot];
        if(w.tipo>=1 && w.tipo<=46 && (w.tipo<=15 || w.total>0))return slot;
    }
    return -1;
}
}
