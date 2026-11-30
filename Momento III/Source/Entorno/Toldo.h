#pragma once
#include "ObjetoJuego.h"
#include "../fisica/MasaResorte.h"
#include "../nucleo/Rectangulo.h"

class Jugador;

enum class EstadoToldo { REPOSO, COMPRIMIDO, REBOTE };    // elige el dibujo: toldo_reposo / _comprimido / _rebote

// Toldo de tienda: trampolín masa–resorte amortiguado (F = −k·y − b·v).
class Toldo : public ObjetoJuego {
public:
    // 'superficie' = parte de arriba del toldo donde se cae. Con los valores por defecto y una caída de ~125 px:
    // hundimiento ≈ 25–33 px; rebote solo ≈ 65–75 px sobre la lona; saltando a tiempo ≈ 265 px (Butters) y
    // ≈ 360 px (Cartman, que hunde más la lona). Medido con tools/bot_nivel2.
    explicit Toldo(const Rectangulo& superficie, double k = 326.0, double b = 3.0);

    void actualizar(double dt) override;                    // avanza el contacto con el jugador, si hay (llamar cada cuadro)
    // El jugador cayó sobre el toldo: lo comprime con su masa y su velocidad de caída.
    void impulsar(Jugador& j);
    // Igual, pero con la velocidad de caída (px/s) que traía justo antes de tocar (el jugador ya aterrizó en el piso del
    // toldo y su velocidad vertical es 0).
    void impulsar(Jugador& j, double velocidadCaida);
    // El jugador presionó saltar durante el contacto: si el toldo está hundido, sale más alto.
    void registrarSalto();
    // El jugador se bajó caminando por un lado: termina el contacto sin rebote.
    void soltar();
    bool sostieneA(const Jugador& j) const { return jugador_ == &j && hayContacto(); }

    bool hayContacto() const { return jugador_ != nullptr && resorte_.enContacto(); }
    EstadoToldo estadoVisual() const;
    const MasaResorte& getResorte() const { return resorte_; }
    const Rectangulo& getSuperficie() const { return superficie_; }

private:
    MasaResorte resorte_;
    Rectangulo superficie_;
    Jugador* jugador_ = nullptr;
    bool rebotando_ = false;
    double tiempoDesdeRebote_ = 1e9;     // para mostrar el dibujo de «rebote» solo un momento
};
