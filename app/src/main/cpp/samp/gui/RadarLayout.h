#pragma once
#include <algorithm>
#include <cmath>
#include <mutex>

// Ajuste experimental do minimapa nativo ao espaço do HUD Android. Não altera
// texturas nem cache. A View e a superfície devem compartilhar a mesma janela;
// insets, recorte e mapeamento real devem ser verificados em Android.
namespace imperio {
struct CirculoRadar { float x, y, raio; bool adaptado; };
class RadarLayout {
public:
    bool publicar(int x, int y, int raio, int largura, int altura) {
        if (largura <= 1 || altura <= 1 || largura > 32768 || altura > 32768 ||
            raio <= 0 || x < 0 || x > largura || y < 0 || y > altura ||
            raio > largura / 2 || raio > altura / 2 ||
            x - raio < 0 || y - raio < 0 || x + raio > largura || y + raio > altura)
            return false;
        std::lock_guard<std::mutex> lock(mu_);
        x_=x; y_=y; r_=raio; w_=largura; h_=altura; valido_=true;
        return true;
    }
    void limpar() {
        std::lock_guard<std::mutex> lock(mu_); valido_=false;
    }
    CirculoRadar obter(float largura, float altura, float escalaAntiga) const {
        if (!std::isfinite(escalaAntiga) || escalaAntiga<=0) escalaAntiga=1;
        CirculoRadar fallback{172*escalaAntiga,172*escalaAntiga,146*escalaAntiga,false};
        if (!std::isfinite(largura) || !std::isfinite(altura) || largura<=1 || altura<=1) return fallback;
        std::lock_guard<std::mutex> lock(mu_);
        if (!valido_) return fallback;
        float sx=largura/static_cast<float>(w_), sy=altura/static_cast<float>(h_);
        // Uma diferença grande normalmente indica orientação/superfície antiga.
        if (std::fabs(sx-sy)>0.05f*std::max(sx,sy)) return fallback;
        return {x_*sx, y_*sy, r_*std::min(sx,sy), true};
    }
private:
    mutable std::mutex mu_;
    int x_=0,y_=0,r_=0,w_=0,h_=0;
    bool valido_=false;
};
}
