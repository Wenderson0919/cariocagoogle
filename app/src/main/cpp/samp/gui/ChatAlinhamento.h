#pragma once
#include <algorithm>
#include <cmath>
namespace imperio {
// Retorna a posição de desenho alinhada à linha, sem alterar a posição contínua
// mantida pelo gesto. O histórico continua móvel mesmo com deltas pequenos.
inline float alinharChat(float y, float linha, float painel, float janela) {
    if(!std::isfinite(y) || !std::isfinite(linha) || !std::isfinite(painel) ||
       !std::isfinite(janela) || linha<=0 || painel<0 || janela<=0) return y;
    if(painel<=janela) return std::max(0.0f, janela-painel);
    const float minimo=janela-painel;
    return std::clamp(std::round(y/linha)*linha,minimo,0.0f);
}
}
