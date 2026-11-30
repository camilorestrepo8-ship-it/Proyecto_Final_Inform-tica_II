#include "Barricada.h"
#include "../personajes/Cartman.h"

Barricada::Barricada(const Vector2D& pies, const std::string& etiqueta, double an, double al)
    : ObjetoJuego(pies, an, al, /*interactuable=*/true), etiqueta_(etiqueta) {}

void Barricada::actualizar(double dt) {
    if (derribada_) tiempoDerribada_ += dt;
}

bool Barricada::puedeDerribar(const Jugador& j) {
    const auto* c = dynamic_cast<const Cartman*>(&j);
    return c != nullptr && c->estaFortachon();
}

bool Barricada::derribar(const Jugador& j) {
    if (derribada_ || !puedeDerribar(j)) return false;
    derribada_ = true;
    tiempoDerribada_ = 0.0;
    return true;
}
