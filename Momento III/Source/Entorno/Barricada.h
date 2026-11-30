#pragma once
#include <string>
#include "ObjetoJuego.h"

class Jugador;

// Barricada de sacos de arena en la calle (Nivel 2). Es un obstáculo sólido: se salta o, si Cartman está
// fortachón (se comió las papas), se derriba de un empujón y deja de estorbar.
class Barricada : public ObjetoJuego {
public:
    // 'pies' = centro de la base sobre la calle. El tamaño coincide con el dibujo (barricada.png).
    Barricada(const Vector2D& pies, const std::string& etiqueta, double ancho = 156.0, double alto = 62.0);

    void actualizar(double dt) override;           // avanza la animación de caída
    static bool puedeDerribar(const Jugador& j);   // solo Cartman fortachón
    bool derribar(const Jugador& j);               // true si la derribó en este llamado
    bool estaDerribada() const { return derribada_; }
    double tiempoDerribada() const { return tiempoDerribada_; }   // anima los sacos cayendo
    const std::string& getEtiqueta() const { return etiqueta_; }

private:
    std::string etiqueta_;                         // etiqueta de su rectángulo de colisión en el mapa
    bool derribada_ = false;
    double tiempoDerribada_ = 0.0;
};
