#pragma once
#include <cmath>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

// Dados mt do protocolo legado. Cópia imutável permite ler na thread do render
// enquanto a UI publica outra. Não filtra mensagens e não desenha por si só.
namespace imperio {
struct PontoRadar { unsigned tipo; float x,y; };
class IconesRadar {
public:
    static constexpr std::size_t LIMITE=1200;
    bool substituir(const float* dados, std::size_t tamanho) {
        if (tamanho%3 || tamanho/3>LIMITE || (tamanho && !dados)) return false;
        auto novos=std::make_shared<std::vector<PontoRadar>>();
        novos->reserve(tamanho/3);
        for (std::size_t i=0;i<tamanho;i+=3) {
            float t=dados[i],x=dados[i+1],y=dados[i+2];
            if (!std::isfinite(t)||t<0||t>63||std::floor(t)!=t||
                !std::isfinite(x)||x< -3000||x>3000||!std::isfinite(y)||y< -3000||y>3000) return false;
            novos->push_back({static_cast<unsigned>(t),x,y});
        }
        std::lock_guard<std::mutex> lock(mu_); pontos_=std::move(novos); return true;
    }
    void limpar() { std::lock_guard<std::mutex> lock(mu_); pontos_.reset(); }
    std::shared_ptr<const std::vector<PontoRadar>> snapshot() const {
        std::lock_guard<std::mutex> lock(mu_); return pontos_;
    }
    static bool visivelNoMini(unsigned tipo) { return tipo<38 && !(tipo>=14 && tipo<=18); }
    static bool visivelNoMapa(unsigned tipo) { return tipo<38; }
private:
    mutable std::mutex mu_;
    std::shared_ptr<const std::vector<PontoRadar>> pontos_;
};
}
