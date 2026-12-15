#pragma once
#include <cstdint>
// Evita colocar na fila o slot comprovadamente vazio no log do aparelho.
// Não considera um COL válido como ausente quando ele tem setores cadastrados.
static constexpr int IC_EMPTY_COL_ID = 25254;
static inline bool icEmptyCollision254(int modelId, uint32_t sectors) {
    return modelId == IC_EMPTY_COL_ID && sectors == 0;
}
