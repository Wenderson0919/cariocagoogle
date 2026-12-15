#pragma once
#include <cstddef>
#include <string>

// Identifica o envelope sem filtrar mensagens nem assumir JSON válido.
// Ao integrar, JSON e todos os efeitos do protocolo devem ser tratados antes
// de uma mensagem ser retirada do chat. Ainda não está ligado ao APK.
namespace imperio {
inline bool corHex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
inline std::size_t inicioProtocolo(const std::string& linha, const char* nome, bool exigeJson) {
    std::size_t i = 0;
    if (!linha.empty() && linha[0] == '[') {
        const auto fim = linha.find("] ");
        if (fim != std::string::npos && fim > 0 && fim <= 12) i = fim + 2;
    }
    while (i + 8 <= linha.size() && linha[i] == '{' && linha[i + 7] == '}') {
        bool valido = true;
        for (std::size_t j = i + 1; j < i + 7; ++j) valido &= corHex(linha[j]);
        if (!valido) break;
        i += 8;
    }
    // Byte SA-MP 0xA7, UTF-8 válido, ou resultado de duas conversões comuns.
    const char* const sinais[] = {"\xA7", "\xC2\xA7", "\xC3\x82\xC2\xA7", "\xD0\x92\xC2\xA7"};
    for (const auto* sinal : sinais) {
        const std::string marca = std::string(sinal) + nome + sinal;
        if (linha.compare(i, marca.size(), marca) != 0) continue;
        std::size_t fim = i + marca.size();
        while (fim < linha.size() && (linha[fim] == ' ' || linha[fim] == '\t')) ++fim;
        if (fim < linha.size() && (!exigeJson || linha[fim] == '{')) return fim;
    }
    return std::string::npos;
}
inline std::size_t inicioHud(const std::string& linha) { return inicioProtocolo(linha, "HUD", true); }
inline std::size_t inicioAcao(const std::string& linha) { return inicioProtocolo(linha, "ACAO", false); }
}
