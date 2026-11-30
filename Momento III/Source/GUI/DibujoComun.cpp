#include "DibujoComun.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ui {
std::string tiempoMMSS(double seg) {
    if (seg < 0) seg = 0;
    const int t = static_cast<int>(std::ceil(seg));
    char b[16];
    std::snprintf(b, sizeof b, "%02d:%02d", t / 60, t % 60);
    return b;
}
std::vector<std::string> envolver(const std::string& t, std::size_t maxCar) {
    std::vector<std::string> lineas;
    std::string actual, palabra;
    auto cerrarPalabra = [&]() {
        if (palabra.empty()) return;
        if (!actual.empty() && actual.size() + 1 + palabra.size() > maxCar) { lineas.push_back(actual); actual.clear(); }
        if (!actual.empty()) actual += ' ';
        actual += palabra;
        palabra.clear();
    };
    for (char ch : t) {
        if (ch == ' ') cerrarPalabra();
        else if (ch == '\n') { cerrarPalabra(); lineas.push_back(actual); actual.clear(); }
        else palabra += ch;
    }
    cerrarPalabra();
    if (!actual.empty()) lineas.push_back(actual);
    return lineas;
}
void panel(Escena& e, double x, double y, double w, double h) { e.rect(x, y, w, h, FONDO_PANEL, BORDE_PANEL, 1.5, 10); }
void barra(Escena& e, double x, double y, double w, double h, double f, Color rel) {
    f = std::clamp(f, 0.0, 1.0);
    e.rect(x, y, w, h, Color(0, 0, 0, 140), Color(255, 255, 255, 90), 1, h / 2);
    if (f > 0.01) e.rect(x + 1, y + 1, (w - 2) * f, h - 2, rel, Color(0, 0, 0, 0), 0, (h - 2) / 2);
}
}  // namespace ui

namespace dib {


bool visibleEnPantalla(const Cam& c, double x, double y, double margen) {
    return x > c.x - margen && x < c.x + Escena::ANCHO + margen && y > c.y - margen && y < c.y + Escena::ALTO + margen;
}

Ancla anclaDe(const std::string& clave) {
    if (clave == "llave") return {31.5, 44};
    if (clave == "pasabocas") return {32, 57};
    if (clave == "capa_aluminio") return {32, 58};
    if (clave == "piedra") return {24, 33};
    if (clave == "espada_bolivar") return {52, 53};
    if (clave == "armario") return {48, 126};
    if (clave == "vitrina_espada" || clave == "vitrina_rota") return {80, 160};
    // Nivel 2
    if (clave == "paraguas_cerrado") return {45, 92};
    if (clave == "barricada") return {80, 93};
    if (clave == "caja") return {48, 93};
    if (clave == "toldo_reposo" || clave == "toldo_comprimido" || clave == "toldo_rebote") return {80, 96};
    if (clave == "carro_escape") return {128, 124};
    if (clave == "meta") return {10, 126};
    { const auto [w, h] = tamImagen(clave); return {w / 2.0, h}; }
}
std::pair<double, double> tamImagen(const std::string& clave) {
    if (clave == "llave" || clave == "pasabocas" || clave == "capa_aluminio" || clave == "icono_alerta" || clave == "icono_sospecha") return {64, 64};
    if (clave == "piedra") return {48, 40};
    if (clave == "espada_bolivar") return {128, 64};
    if (clave == "armario") return {96, 128};
    if (clave == "vitrina_espada" || clave == "vitrina_rota") return {160, 160};
    if (clave == "candelabro") return {128, 246};
    if (clave == "reflector") return {112, 80};
    if (clave == "haz_reflector") return {320, 160};
    if (clave == "luz_candelabro") return {256, 256};
    if (clave == "ondas_ruido") return {96, 96};
    // Nivel 2
    if (clave == "paraguas_abierto" || clave == "paraguas_cerrado" || clave == "caja") return {96, 96};
    if (clave == "barricada" || clave == "toldo_reposo" || clave == "toldo_comprimido" || clave == "toldo_rebote") return {160, 96};
    if (clave == "carro_escape") return {256, 128};
    if (clave == "meta") return {64, 128};
    if (clave == "bala") return {64, 32};
    if (clave == "nube_gas_0" || clave == "nube_gas_1" || clave == "nube_gas_2") return {128, 128};
    if (clave.rfind("tramo", 0) == 0) return {1280, 720};
    if (clave.rfind("capa", 0) == 0 && clave != "capa_aluminio") return {2560, 720};
    return {64, 64};
}

// Dibuja una imagen suelta con su «pie» (centro-abajo de la figura) en el punto del mundo p.
Cmd& pegarEnSuelo(Escena& e, const std::string& clave, const Vector2D& p, const Cam& c, double escala) {
    const auto [iw, ih] = tamImagen(clave);
    const Ancla a = anclaDe(clave);
    return e.sprite(clave, p.x - c.x - a.cx * escala, p.y - c.y - a.abajo * escala, iw * escala, ih * escala);
}

// ---------------------------------------------------------------- personajes
Cmd& pegarPersonaje(Escena& e, const HojaSprites& h, const CeldaSprite& cel, const Vector2D& pies, const Cam& c, bool espejo,
                    double escala) {
    const double w = h.anchoCuadro * escala, hh = h.altoCuadro * escala;
    // si se espeja, el punto de los pies se espeja también dentro del cuadro
    const double px = espejo ? (h.anchoCuadro - h.piesX) : h.piesX;
    Cmd& s = e.sprite(h.clave, pies.x - c.x - px * escala, pies.y - c.y - h.piesY * escala, w, hh);
    s.sx = cel.sx; s.sy = cel.sy; s.sw = cel.sw; s.sh = cel.sh;
    s.espejo = espejo;
    return s;
}

std::string animacionJugador(const Jugador& j, const HojaSprites& h, double& tiempo, double tMundo) {
    tiempo = tMundo;
    const Vector2D v = j.getVelocidad();
    if (!j.estaVivo()) return "hurt";
    if (j.estaAgachado()) { tiempo = std::fabs(v.x) > 5 ? tMundo : 0.0; return "crouch"; }
    switch (j.getEstado()) {
        case EstadoAnimacion::TREPAR: tiempo = std::fabs(v.y) > 1.0 ? tMundo : 0.0; return "climb";
        case EstadoAnimacion::LANZAR: case EstadoAnimacion::ATACAR: return h.tiene("throw") ? "throw" : "idle";
        case EstadoAnimacion::SALTAR: {                       // 3 cuadros: subiendo · punto más alto · bajando
            const int f = v.y < -120.0 ? 0 : (v.y > 120.0 ? 2 : 1);
            tiempo = (f + 0.01) / std::max(1.0, h.anims.at("jump").fps);
            return "jump";
        }
        case EstadoAnimacion::CORRER: return "run";
        case EstadoAnimacion::CAMINAR: return std::fabs(v.x) > 5.0 ? "walk" : "idle";
        case EstadoAnimacion::HERIDO: case EstadoAnimacion::MUERTO: return "hurt";
        default: return "idle";
    }
}


void dibujarMensajes(Escena& e, const std::deque<MensajeNivel>& ms, const std::string& pista, double y) {
    for (auto it = ms.begin(); it != ms.end(); ++it) {
        const int a = static_cast<int>(255 * std::clamp(it->restante / 0.6, 0.0, 1.0));
        const auto lineas = ui::envolver(it->texto, 62);
        const double h = 14 + 22.0 * lineas.size();
        e.rect(640 - 340, y, 680, h, Color(12, 14, 28, std::min(215, a)), Color(255, 196, 61, std::min(140, a)), 1.5, 8);
        for (std::size_t k = 0; k < lineas.size(); ++k) e.texto(640, y + 7 + 22.0 * k, lineas[k], 18, Color(255, 255, 255, a), Alineacion::CENTRO);
        y += h + 6;
    }
    if (!pista.empty()) {                                      // walkie-talkie del otro personaje (tecla H)
        const auto lineas = ui::envolver(pista, 62);
        const double h = 16 + 24.0 * lineas.size();
        ui::panel(e, 640 - 340, y, 680, h);
        e.rect(640 - 340, y, 6, h, ui::ACENTO, Color(0, 0, 0, 0), 0, 3);
        for (std::size_t k = 0; k < lineas.size(); ++k) e.texto(640 - 322, y + 8 + 24.0 * k, lineas[k], 18, ui::TEXTO);
    }
}

void dibujarColisiones(Escena& e, const MapaCuadricula& mapa, const Jugador* j, const Cam& c) {
    for (const Colision& k : mapa.colisiones()) {
        if (!k.activa) continue;
        if (k.caja.derecha() < c.x || k.caja.x > c.x + Escena::ANCHO || k.caja.abajo() < c.y || k.caja.y > c.y + Escena::ALTO) continue;
        const Color col = k.tipo == TipoTile::AGUA ? Color(40, 120, 255, 220) : (k.tipo == TipoTile::PLATAFORMA ? Color(80, 255, 120, 200) : Color(0, 255, 255, 180));
        e.rect(k.caja.x - c.x, k.caja.y - c.y, k.caja.ancho, k.caja.alto, Color(0, 0, 0, 0), col, 1.5);
    }
    if (j) { const Rectangulo b = j->getCaja(); e.rect(b.x - c.x, b.y - c.y, b.ancho, b.alto, Color(0, 0, 0, 0), Color(255, 0, 255, 220), 2); }
}
}  // namespace dib
