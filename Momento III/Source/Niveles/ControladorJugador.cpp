#include "ControladorJugador.h"
#include <algorithm>
#include <cmath>

void ControladorJugador::avanzar(Jugador& j, const EntradaJugador& in, double dt, PisoEncerado* piso) {
    const MapaCuadricula& mapa = *mapa_;
    j.correr(in.correr);
    manejarEscalera(j, in);

    // agacharse (solo en el piso, y no se levanta si el techo lo golpearía)
    if (in.abajo && !in.arriba && j.estaEnSuelo() && !j.estaEnEscalera()) j.agacharse(true);
    else if (j.estaAgachado() && puedeLevantarse(j)) j.agacharse(false);

    const double hw = j.getAncho() / 2.0 - 4.0;
    if (!j.estaEnEscalera()) {
        const Vector2D p = j.getPosicion();
        const Soporte s = mapa.soporteBajoPies(p.x - hw, p.x + hw, p.y);
        j.setSueloY(s.hay ? s.y : mapa.altoPx() + 600.0);
        if (j.estaEnSuelo() && piso) piso->aplicarA(j);            // μ = 0,08 sobre el encerado, 0,6 en el resto
        j.mover(Vector2D(in.ejeX, 0.0), dt);
        if (in.saltar) j.saltar();
    }
    j.actualizar(dt);

    if (j.estaEnEscalera()) {
        // la escalera limita el recorrido; al llegar abajo al piso, aterriza
        Vector2D p = j.getPosicion();
        if (escaleraActual_) p.y = std::clamp(p.y, escaleraActual_->caja.y, escaleraActual_->caja.abajo());
        j.setPosicion(p);
        const Soporte s = mapa.soporteBajoPies(p.x - hw, p.x + hw, p.y, 1.0);
        if (in.abajo && s.hay && p.y >= s.y - 0.5) { j.setEnEscalera(false); j.aterrizar(s.y); }
    } else {
        resolverColisiones(j);
        // se salió del borde del piso: cae
        if (j.estaEnSuelo()) {
            const Vector2D p = j.getPosicion();
            const Soporte s2 = mapa.soporteBajoPies(p.x - hw, p.x + hw, p.y);
            if (!s2.hay || s2.y > p.y + 3.0) j.caer();
        }
    }
    Vector2D p = j.getPosicion();
    p.x = std::clamp(p.x, j.getAncho() / 2.0, mapa.anchoPx() - j.getAncho() / 2.0);
    j.setPosicion(p);
}

void ControladorJugador::manejarEscalera(Jugador& j, const EntradaJugador& in) {
    const Vector2D p = j.getPosicion();
    if (!j.estaEnEscalera()) {
        if (!(in.arriba || in.abajo)) return;
        const Colision* e = mapa_->escaleraEn(p.x, p.y, 8.0);
        if (!e) return;
        // "abajo" en el piso es agacharse, salvo que la escalera siga hacia abajo (borde de una escotilla)
        if (in.abajo && !in.arriba && j.estaEnSuelo() && !(e->caja.abajo() > p.y + 20.0)) return;
        j.agacharse(false);
        j.setEnEscalera(true);
        j.setPosicion({e->caja.x + e->caja.ancho / 2.0, p.y});
        escaleraActual_ = e;
    }
    const double dir = (in.abajo ? 1.0 : 0.0) - (in.arriba ? 1.0 : 0.0);
    j.trepar(dir);
    if (in.saltar) { j.saltar(); return; }                            // salta desde la escalera
    if (std::fabs(in.ejeX) > 0.5 && dir == 0.0) { j.setEnEscalera(false); j.caer(); }   // se suelta hacia un lado
}

bool ControladorJugador::puedeLevantarse(const Jugador& j) const {
    const Vector2D p = j.getPosicion();
    const double w = j.getAncho(), h = j.getAltoNormal();
    return mapa_->chocaSolido(Rectangulo(p.x - w / 2.0, p.y - h, w, h - 1.0)) == nullptr;
}

void ControladorJugador::resolverColisiones(Jugador& j) const {
    for (int iter = 0; iter < 4; ++iter) {
        Rectangulo c = j.getCaja();
        const Colision* r = mapa_->chocaSolido(c);
        if (!r) break;
        const double ox = std::min(c.derecha(), r->caja.derecha()) - std::max(c.x, r->caja.x);
        const double oy = std::min(c.abajo(), r->caja.abajo()) - std::max(c.y, r->caja.y);
        Vector2D p = j.getPosicion(), v = j.getVelocidad();
        if (oy <= ox) {
            if (c.centro().y < r->caja.centro().y) {                  // por encima: aterriza
                j.aterrizar(r->caja.y);
            } else {                                                  // por debajo: se golpea la cabeza con el techo
                p.y = r->caja.abajo() + j.getAlto();
                j.setPosicion(p);
                if (v.y < 0.0) { v.y = 0.0; j.setVelocidad(v); }
            }
        } else {
            const bool derecha = c.centro().x < r->caja.centro().x;
            p.x = derecha ? r->caja.x - j.getAncho() / 2.0 : r->caja.derecha() + j.getAncho() / 2.0;
            j.setPosicion(p);
            if (std::fabs(v.x) > 220.0 && j.estaEnSuelo()) j.encolarRuido(TipoRuido::CAIDA, 0.8);   // se estrelló a toda velocidad
            v.x = 0.0;
            j.setVelocidad(v);
        }
    }
}
