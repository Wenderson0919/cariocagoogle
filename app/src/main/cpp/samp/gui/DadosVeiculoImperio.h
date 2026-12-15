#pragma once
#include <algorithm>
#include <cmath>
#include <mutex>

// Ponte experimental; estado publicado pela thread do jogo e lido pela UI.
// Não consulta memória do motor e não efetua comandos por conta própria.
namespace imperio {
struct DadosVeiculo {
    bool presente=false, motorista=false;
    float velocidade=0, saude=0;
    int motor=-1, farol=-1, id=-1;
};
class CaixaVeiculo {
public:
    void atualizar(bool presente, bool motorista, int id, float velocidade, float saude, int motor, int farol) {
        DadosVeiculo d;
        if (presente && id>0 && id<65535 && std::isfinite(velocidade) && std::isfinite(saude)) {
            d.presente=true;d.motorista=motorista;d.id=id;
            d.velocidade=std::clamp(velocidade,0.0f,999.0f);
            d.saude=std::clamp(saude,0.0f,1000.0f);
            d.motor=(motor==0 || motor==1)?motor:-1;
            d.farol=(farol==0 || farol==1)?farol:-1;
        }
        std::lock_guard<std::mutex> l(mutex_);if(sistemaAtivo_)estado_=d;
    }
    void sistema(bool ativo) { std::lock_guard<std::mutex> l(mutex_);sistemaAtivo_=ativo;if(!ativo)estado_=DadosVeiculo{}; }
    void limpar() { std::lock_guard<std::mutex> l(mutex_);estado_=DadosVeiculo{}; }
    DadosVeiculo snapshot() const { std::lock_guard<std::mutex> l(mutex_);return estado_; }
private:
    mutable std::mutex mutex_;
    bool sistemaAtivo_=false;
    DadosVeiculo estado_;
};
}
