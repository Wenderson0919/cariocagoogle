#pragma once
#include <atomic>
namespace imperio {
// Estado lido pela thread do desenho/toque e alterado pela thread Java.
// Não modifica a visibilidade do widget nem descarta mensagens.
inline std::atomic<bool> chatRecolhido{false};
}
