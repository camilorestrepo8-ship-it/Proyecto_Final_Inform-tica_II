#include "SonidosJugador.h"
#include <algorithm>
#include <cmath>
#include "../personajes/Butters.h"
#include "../personajes/Cartman.h"

namespace {
bool fortachon(const Jugador& j) { auto* c = dynamic_cast<const Cartman*>(&j); return c && c->estaFortachon(); }
bool berrinche(const Jugador& j) { auto* c = dynamic_cast<const Cartman*>(&j); return c && c->estaEnBerrinche(); }
bool alterEgo(const Jugador& j) { auto* b = dynamic_cast<const Butters*>(&j); return b && b->estaAlterEgo(); }
}  // namespace

void SonidosJugador::reiniciar(const Jugador& j) {
    iniciado_ = true;
    saltos_ = j.saltos();
    aterrizajes_ = j.aterrizajes();
    paraguas_ = j.tieneParaguasAbierto();
    escondido_ = j.estaEscondido();
    fortachon_ = fortachon(j);
    berrinche_ = berrinche(j);
    alterEgo_ = alterEgo(j);
    pos_ = j.getPosicion();
    recorrido_ = 0.0;
}

void SonidosJugador::observar(const Jugador& j, std::vector<EventoSonido>& salida) {
    if (!iniciado_) { reiniciar(j); return; }
    auto sonar = [&](Sonido s, double v) { salida.push_back(EventoSonido{s, std::clamp(v, 0.0, 1.0)}); };

    if (j.saltos() != saltos_) sonar(Sonido::SALTO, j.getTipo() == TipoPersonaje::CARTMAN ? 1.0 : 0.85);
    if (j.aterrizajes() != aterrizajes_) {
        const double v = j.velocidadUltimoAterrizaje();
        if (v >= ATERRIZAJE_VEL_MIN) sonar(Sonido::ATERRIZAJE, 0.35 + v / 900.0);
        recorrido_ = 0.0;                                            // el aterrizaje ya «es» un paso
    }
    if (j.tieneParaguasAbierto() && !paraguas_) sonar(Sonido::PARAGUAS, 1.0);
    if (j.estaEscondido() != escondido_) sonar(Sonido::ARMARIO, j.estaEscondido() ? 1.0 : 0.8);   // entra o sale
    if (fortachon(j) && !fortachon_) sonar(Sonido::CARTMAN_COME, 1.0);
    if (berrinche(j) && !berrinche_) sonar(Sonido::CARTMAN_RABIETA, 1.0);
    if (alterEgo(j) && !alterEgo_) sonar(Sonido::BUTTERS_GRITO, 1.0);

    // pasos: suenan cada ZANCADA px recorridos en el piso (o en la escalera)
    const Vector2D p = j.getPosicion();
    const double dx = std::fabs(p.x - pos_.x), dy = std::fabs(p.y - pos_.y);
    if (dx > SALTO_TELETRANSPORTE || dy > SALTO_TELETRANSPORTE) {
        recorrido_ = 0.0;                                            // reapareció: no son pasos
    } else if (j.estaVivo() && !j.estaEscondido() && j.estaEnEscalera()) {
        recorrido_ += dy;
        if (recorrido_ >= ZANCADA_ESCALERA) { recorrido_ = 0.0; sonar(Sonido::PASOS, 0.45); }
    } else if (j.estaVivo() && !j.estaEscondido() && j.estaEnSuelo() && std::fabs(j.getVelocidad().x) > 20.0) {
        recorrido_ += dx;
        const double zancada = j.estaCorriendo() ? ZANCADA * 1.25 : ZANCADA;
        if (recorrido_ >= zancada) {
            recorrido_ = 0.0;
            double v = j.estaCorriendo() ? 0.85 : 0.6;
            if (j.estaAgachado()) v = 0.3;
            if (j.getTipo() == TipoPersonaje::BUTTERS) v *= 0.8;      // Butters pisa más suave (y hace menos ruido)
            sonar(Sonido::PASOS, v);
        }
    }

    saltos_ = j.saltos();
    aterrizajes_ = j.aterrizajes();
    paraguas_ = j.tieneParaguasAbierto();
    escondido_ = j.estaEscondido();
    fortachon_ = fortachon(j);
    berrinche_ = berrinche(j);
    alterEgo_ = alterEgo(j);
    pos_ = p;
}
