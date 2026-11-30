#include "PenduloAmortiguado.h"
#include <algorithm>
#include <cmath>
#include "../nucleo/Errores.h"

PenduloAmortiguado::PenduloAmortiguado(double longitud, double theta0Rad, double gamma, double gravedad)
    : OsciladorAmortiguado(theta0Rad, gamma, std::sqrt(gravedad / std::max(longitud, 1e-9)), gravedad),
      longitud_(longitud) {
    // ω₀ = √(g/L): sin cuerda (L ≤ 0) el péndulo no existe; la longitud viene del JSON del candelabro
    if (longitud <= 0.0) throw ErrorParametro("PenduloAmortiguado: la longitud de la cuerda debe ser mayor que 0");
}

Vector2D PenduloAmortiguado::posicionExtremo(const Vector2D& pivote, double tt) const {
    const double th = anguloEn(tt);
    return {pivote.x + longitud_ * std::sin(th), pivote.y + longitud_ * std::cos(th)};
}

double PenduloAmortiguado::periodo() const {
    const double w = omegaAmortiguada();
    return w > 0.0 ? 2.0 * M_PI / w : 0.0;
}
