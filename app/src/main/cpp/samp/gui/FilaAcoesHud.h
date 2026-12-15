#pragma once
#include <deque>
#include <mutex>
#include <string>
#include <vector>

// Núcleo testável para passar toques da UI Android à thread do jogo. Não
// conectado ao APK. Somente ações conhecidas; jamais executa texto da rede.
// A Activity define sistema(true/false) no resume/pause; a thread do jogo
// define jogo(true/false) a cada ciclo. Perda de qualquer condição limpa a fila.
namespace imperio {
class FilaAcoesHud {
public:
    enum class Acao { Menu, Entrar, Sair, Interagir, Obra, TrocarArma, Motor, Farol, ConfigGraficos, Mercado, MonarcaCoins };
    static constexpr std::size_t LIMITE = 16;
    bool adicionar(Acao a) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!sistema_ || !jogo_ || fila_.size() >= LIMITE) return false;
        fila_.push_back(a); return true;
    }
    std::vector<Acao> retirar() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!sistema_ || !jogo_) { fila_.clear(); return {}; }
        std::vector<Acao> saida(fila_.begin(), fila_.end()); fila_.clear(); return saida;
    }
    void sistema(bool ativo) { std::lock_guard<std::mutex> lock(mutex_); sistema_ = ativo; if(!ativo) fila_.clear(); }
    void jogo(bool ativo) { std::lock_guard<std::mutex> lock(mutex_); jogo_ = ativo; if(!ativo) fila_.clear(); }
    static const char* comando(Acao a) {
        switch(a) {
        case Acao::Menu: return "/imenu";
        case Acao::Entrar: return "/entrar";
        case Acao::Sair: return "/sair";
        case Acao::Interagir: return "/interagir";
        case Acao::Obra: return "/obraacao";
        case Acao::Mercado: return "/mercadoace";
        case Acao::Motor: return "/motor";
        case Acao::Farol: return "/farol";
        case Acao::TrocarArma: return nullptr; // exige interface nativa de armas real
        case Acao::ConfigGraficos: return nullptr;
        case Acao::MonarcaCoins: return "/coins";
        }
        return nullptr;
    }
private:
    std::mutex mutex_;
    std::deque<Acao> fila_;
    bool sistema_ = false;
    bool jogo_ = false;
};
}
