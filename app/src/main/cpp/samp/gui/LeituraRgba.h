#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>

namespace imperio {
// O leitor deve retornar a quantidade de bytes ou <=0 se interrompido. Não
// assume que um único read preencha uma linha; respeita a stride RenderWare.
template<class Read>
bool lerRgba(Read read, uint8_t* destino, std::size_t stride,
             std::size_t largura, std::size_t altura) {
    if (!destino || !largura || !altura || largura > std::numeric_limits<std::size_t>::max()/4) return false;
    const std::size_t linha=largura*4;
    if (stride<linha || altura>std::numeric_limits<std::size_t>::max()/stride) return false;
    for(std::size_t y=0;y<altura;++y) {
        std::size_t total=0;
        while(total<linha) {
            const auto n=read(destino+y*stride+total,linha-total);
            if(n<=0 || static_cast<std::size_t>(n)>linha-total) return false;
            total+=static_cast<std::size_t>(n);
        }
    }
    return true;
}
}
