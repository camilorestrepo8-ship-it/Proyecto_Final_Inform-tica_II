#include "RenderNivel1.h"
#include <algorithm>
#include <cmath>
#include "Animador.h"

namespace {
using namespace dib;

// Cuánto llega a ver el guardia hacia (cos a, sin a), cortado por muros y pisos.
double alcanceLibre(const MapaCuadricula& m, const Vector2D& ojo, double ang, double max) {
    const Vector2D d(std::cos(ang), std::sin(ang));
    double lo = 0.0;
    for (double t = 16.0; t <= max + 8.0; t += 16.0) {
        const double tt = std::min(t, max);
        if (!m.lineaDeVision(ojo, ojo + d * tt)) {
            double a = lo, b = tt;
            for (int i = 0; i < 4; ++i) { const double mid = (a + b) / 2; (m.lineaDeVision(ojo, ojo + d * mid) ? a : b) = mid; }
            return a;
        }
        lo = tt;
        if (tt >= max) break;
    }
    return max;
}

void dibujarCono(Escena& e, const MapaCuadricula& m, const Policia& g, const Cam& c, Color col) {
    const AgenteInteligente* ag = g.getAgente();
    if (!ag) return;
    const double dir = g.getDireccionVista();
    const double alcance = ag->percepcion.alcanceVision * (m.esOscura(g.getPosicion()) ? 0.5 : 1.0);
    const double mitad = ag->percepcion.anguloVision;
    const Vector2D ojo(g.getPosicion().x, g.getPosicion().y - g.getAlto() * 0.87);
    const double centro = dir >= 0 ? 0.0 : 3.14159265358979323846;
    std::vector<Vector2D> pts;
    pts.push_back(Vector2D(ojo.x - c.x, ojo.y - c.y));
    const int N = 10;
    for (int k = 0; k <= N; ++k) {
        const double a = centro + (-mitad + 2.0 * mitad * k / N);
        const double r = alcanceLibre(m, ojo, a, alcance);
        pts.push_back(Vector2D(ojo.x - c.x + std::cos(a) * r, ojo.y - c.y + std::sin(a) * r));
    }
    e.poligono(pts, col);
}

Color colorRuido(TipoRuido t) {
    switch (t) {
        case TipoRuido::PASOS: return Color(255, 255, 255);
        case TipoRuido::OBJETO_LANZADO: return Color(255, 224, 90);
        case TipoRuido::VIDRIO_ROTO: return Color(255, 90, 90);
        case TipoRuido::CAIDA: return Color(255, 160, 70);
        case TipoRuido::GRITO: return Color(200, 130, 255);
    }
    return Color(255, 255, 255);
}

std::string nombreSala(const NivelInfiltracion& n) {
    const auto s = n.getCamara().getSalaActual();
    for (const SalaInfo& sala : n.getMapa().salas())
        if (sala.fila == s.first && sala.col == s.second) return sala.nombre;
    return "";
}

// ---------------------------------------------------------------- HUD
void dibujarHUD(Escena& e, const NivelInfiltracion& n, const Recursos& rec, const OpcionesVista& op) {
    (void)rec;
    const Jugador* j = n.getJugador();
    const double restante = n.getReloj().tiempoRestante();
    const bool urgente = restante <= 30.0;
    const double t = n.tiempoMundo();

    // --- reloj y capturas (arriba a la izquierda)
    ui::panel(e, 12, 12, 262, 86);
    e.texto(26, 18, "TIEMPO", 13, ui::TEXTO_SUAVE);
    const bool parpadeo = urgente && std::fmod(t, 1.0) < 0.5;
    e.texto(26, 32, ui::tiempoMMSS(restante), 36, (urgente ? (parpadeo ? Color(255, 255, 255) : ui::ROJO) : ui::TEXTO), Alineacion::IZQ, true);
    e.texto(150, 18, "CAPTURAS", 13, ui::TEXTO_SUAVE);
    for (int i = 0; i < Const::CAPTURAS_MAX; ++i) {
        const double cx = 166 + i * 34, cy = 52;
        const bool perdida = i < n.getCapturas();
        e.elipse(cx, cy, 12, 12, perdida ? Color(60, 20, 20, 255) : Color(86, 200, 110, 255), Color(255, 255, 255, 200), 2);
        if (perdida) {
            e.linea(cx - 7, cy - 7, cx + 7, cy + 7, ui::ROJO, 3);
            e.linea(cx - 7, cy + 7, cx + 7, cy - 7, ui::ROJO, 3);
        }
    }
    e.texto(26, 74, std::string("-20 s por captura  ·  ") + PerfilDificultad::nombre(n.getDificultad()), 12, ui::TEXTO_SUAVE);

    // --- alarma (arriba al centro)
    if (n.alarmaActiva()) {
        const double f = n.alarmaRestante() / Const::DURACION_ALARMA;
        const double pulso = 0.5 + 0.5 * std::sin(t * 8.0);
        e.rect(430, 12, 420, 58, Color(120, 10, 10, 215), Color(255, 120, 100, 150 + static_cast<int>(100 * pulso)), 2, 10);
        e.texto(640, 16, "¡ALARMA!  " + std::to_string(static_cast<int>(std::ceil(n.alarmaRestante()))) + " s", 24, Color(255, 235, 230), Alineacion::CENTRO, true);
        ui::barra(e, 450, 50, 380, 12, f, ui::ROJO);
    }

    // --- inventario (arriba a la derecha)
    {
        std::vector<std::pair<std::string, std::string>> fila;       // (imagen, texto)
        if (j && j->cantidad(TipoItem::LLAVE) > 0) fila.push_back({"llave", "Llave"});
        if (n.tieneEspada()) fila.push_back({"espada_bolivar", "Espada"});
        if (j && j->cantidad(TipoItem::PASABOCAS) > 0) fila.push_back({"pasabocas", "x" + std::to_string(j->cantidad(TipoItem::PASABOCAS))});
        if (j && j->cantidad(TipoItem::CAPA_ALUMINIO) > 0) fila.push_back({"capa_aluminio", "Capa"});
        if (j) fila.push_back({"piedra", "x" + std::to_string(j->cantidad(TipoItem::PIEDRA))});
        const double w = 22 + 82.0 * fila.size();
        const double x0 = Escena::ANCHO - 12 - w;
        ui::panel(e, x0, 12, w, 70);
        e.texto(x0 + 12, 16, "OBJETOS", 12, ui::TEXTO_SUAVE);
        for (std::size_t i = 0; i < fila.size(); ++i) {
            const double ix = x0 + 12 + 82.0 * i;
            const auto [iw, ih] = tamImagen(fila[i].first);
            const double s = fila[i].first == "espada_bolivar" ? 0.5 : 0.62;
            e.sprite(fila[i].first, ix + (74 - iw * s) / 2 - 8, 26 + (40 - ih * s) / 2 - 4, iw * s, ih * s);
            e.texto(ix + 37, 56, fila[i].second, 14, ui::TEXTO, Alineacion::CENTRO);
        }
    }

    // --- nombre de la sala (abajo a la izquierda) y ayuda de controles
    e.rect(12, 686, 230, 26, Color(12, 14, 28, 170), Color(0, 0, 0, 0), 0, 8);
    e.texto(24, 691, nombreSala(n), 15, ui::TEXTO, Alineacion::IZQ, true);
    const bool cartman = j && j->getTipo() == TipoPersonaje::CARTMAN;
    const std::string ayuda = std::string("E: interactuar   Q: ") + (cartman ? "comer papas" : "capa de aluminio") +
                              "   Clic: apuntar y lanzar   H: pista   P: pausa";
    e.texto(Escena::ANCHO - 14, 694, ayuda, 13, Color(255, 255, 255, 190), Alineacion::DER);

    // --- mensajes y pista (arriba al centro, debajo de los paneles: así nunca tapan al personaje ni la puntería)
    dibujarMensajes(e, n.mensajes(), op.pistaRestante > 0.0 ? n.pista() : std::string(), n.alarmaActiva() ? 80 : 20);
}
}  // namespace

// =============================================================================================
void dibujarNivel1(Escena& e, const NivelInfiltracion& n, const Recursos& rec, const OpcionesVista& op) {
    e.limpiar();
    const Camara& cam = n.getCamara();
    const Cam c{cam.getPosicion().x, cam.getPosicion().y};
    const double t = n.tiempoMundo();
    const MapaCuadricula& mapa = n.getMapa();
    const Jugador* j = n.getJugador();

    // 1) fondo de la sala actual
    {
        Cmd& f = e.sprite("fondo1", 0, 0, Escena::ANCHO, Escena::ALTO);
        f.sx = c.x; f.sy = c.y; f.sw = Escena::ANCHO; f.sh = Escena::ALTO;
    }
    // salas interiores: penumbra (los guardias ven a la mitad de distancia)
    {
        const auto s = cam.getSalaActual();
        for (const SalaInfo& sala : mapa.salas())
            if (sala.fila == s.first && sala.col == s.second && sala.oscura) e.rect(0, 0, Escena::ANCHO, Escena::ALTO, Color(8, 6, 30, 70));
    }

    // 2) puerta con llave abierta: se tapa la hoja de la puerta dibujada en el fondo
    if (n.puertaAbierta()) {
        const Rectangulo& p = n.cajaPuerta();
        if (visibleEnPantalla(c, p.x, p.y)) {
            e.rect(p.x - c.x, p.y - c.y, p.ancho, p.alto, Color(38, 24, 16), Color(0, 0, 0, 0), 0);
            e.rect(p.x - c.x, p.y - c.y, 6, p.alto, Color(90, 58, 34));
        }
    }

    // 3) armarios
    for (const Escondite* a : n.escondites()) {
        if (!visibleEnPantalla(c, a->getPosicion().x, a->getPosicion().y)) continue;
        Cmd& s = pegarEnSuelo(e, "armario", a->getPosicion(), c, 1.05);
        if (a->estaOcupado()) s.opacidad = 0.92;
    }

    // 4) vitrina
    if (const Vitrina* v = n.getVitrina()) {
        if (visibleEnPantalla(c, v->getPosicion().x, v->getPosicion().y))
            pegarEnSuelo(e, v->estaRota() ? "vitrina_rota" : "vitrina_espada", v->getPosicion(), c, 1.0);
    }

    // 5) candelabros (se mecen) y su halo de luz
    for (const Candelabro* cd : n.candelabros()) {
        const Vector2D piv = cd->getPosicion();
        if (!visibleEnPantalla(c, piv.x, piv.y + 100)) continue;
        const double L = cd->getAlto();
        const double s = L / 200.0;
        Cmd& sp = e.sprite("candelabro", piv.x - c.x - 64 * s, piv.y - c.y, 128 * s, 246 * s);
        sp.rot = -cd->anguloActual();                     // positivo = horario en pantalla
        sp.px = piv.x - c.x; sp.py = piv.y - c.y;
        const Vector2D luz = cd->posicionLuz();
        const double r = cd->getRadioLuz() * 1.25;
        Cmd& h = e.sprite("luz_candelabro", luz.x - c.x - r, luz.y - c.y - r, 2 * r, 2 * r);
        h.aditivo = true; h.opacidad = 0.55 + 0.08 * std::sin(t * 7.0 + piv.x);
    }

    // 6) reflector: haz y cabeza giratoria
    if (const Reflector* r = n.reflector()) {
        const Vector2D eje = r->eje();
        if (visibleEnPantalla(c, eje.x, eje.y, 500)) {
            const double s = r->getAlcance() / 320.0;
            Cmd& haz = e.sprite("haz_reflector", eje.x - c.x, eje.y - c.y - 80 * s, 320 * s, 160 * s);
            haz.rot = r->anguloHaz(); haz.px = eje.x - c.x; haz.py = eje.y - c.y; haz.opacidad = 0.6;
            Cmd& cab = e.sprite("reflector", eje.x - c.x - 40, eje.y - c.y - 40, 112, 80);
            cab.rot = r->anguloHaz(); cab.px = eje.x - c.x; cab.py = eje.y - c.y;
        }
    }

    // 7) objetos recogibles
    for (const Item* it : n.items()) {
        if (!it->estaActivo()) continue;
        Vector2D p = it->getPosicion();
        if (!visibleEnPantalla(c, p.x, p.y)) continue;
        const double bob = 3.0 * std::sin(t * 3.0 + p.x * 0.01);
        std::string clave;
        double escala = 0.9;
        switch (it->getTipoItem()) {
            case TipoItem::LLAVE: clave = "llave"; escala = 1.0; break;
            case TipoItem::ESPADA: clave = "espada_bolivar"; escala = 0.75; p.y -= 75; break;
            case TipoItem::PASABOCAS: clave = "pasabocas"; break;
            case TipoItem::CAPA_ALUMINIO: clave = "capa_aluminio"; break;
            case TipoItem::PIEDRA: clave = "piedra"; escala = 0.9; break;
            default: continue;
        }
        const bool importante = it->getTipoItem() == TipoItem::LLAVE || it->getTipoItem() == TipoItem::ESPADA;
        if (importante) {                                   // brillo pulsante para que se note
            const double pr = 26 + 4 * std::sin(t * 4.0);
            e.elipse(p.x - c.x, p.y - c.y - 14 + bob, pr, pr, Color(255, 214, 90, 55));
        }
        Vector2D q = p; q.y += bob;
        pegarEnSuelo(e, clave, q, c, escala);
    }

    // 8) ondas de ruido
    for (const OndaRuido& o : n.ondas()) {
        if (!visibleEnPantalla(c, o.pos.x, o.pos.y, 700)) continue;
        const double f = std::clamp(o.edad / o.duracion, 0.0, 1.0);
        const double r = std::min(700.0, o.radioMax) * f;
        const Color col = colorRuido(o.tipo);
        e.elipse(o.pos.x - c.x, o.pos.y - c.y, r, r, col.conAlfa(14), col.conAlfa(static_cast<int>(190 * (1.0 - f))), 3);
    }

    // 9) conos de visión y guardias
    for (const Policia* g : n.guardias()) {
        if (!visibleEnPantalla(c, g->getPosicion().x, g->getPosicion().y)) continue;
        const AgenteInteligente* ag = g->getAgente();
        const IconoAgente ic = ag ? ag->icono() : IconoAgente::NINGUNO;
        if (op.mostrarConos && !g->estaAturdido()) {
            const Color col = ic == IconoAgente::ALERTA ? Color(255, 70, 50, 62) : (ic == IconoAgente::SOSPECHA ? Color(255, 170, 40, 55) : Color(255, 240, 120, 42));
            dibujarCono(e, mapa, *g, c, col);
        }
        if (const HojaSprites* h = rec.hoja("policia")) {
            std::string anim = "idle";
            double tiempo = t + g->getPosicion().x * 0.003;                      // desfase para que no marchen al unísono
            const Vector2D v = g->getVelocidad();
            if (g->estaAturdido()) anim = "herido";
            else if (ag && ag->estado == EstadoAgente::CAPTURA) anim = "ataque";
            else if (ag && ag->estado == EstadoAgente::ALERTA) anim = "alerta";
            else if (ag && ag->estado == EstadoAgente::PERSEGUIR) anim = std::fabs(v.x) > 5 ? "run" : "idle";
            else anim = std::fabs(v.x) > 5 ? "walk" : "idle";
            pegarPersonaje(e, *h, celdaDe(*h, anim, tiempo), g->getPosicion(), c, g->getDireccionVista() < 0);
        }
        if (ic != IconoAgente::NINGUNO) {                                         // «?» y «!» sobre la cabeza
            const double sc = ic == IconoAgente::ALERTA ? 46 : 40;
            const double bob = 3.0 * std::sin(t * 9.0);
            e.sprite(ic == IconoAgente::ALERTA ? "icono_alerta" : "icono_sospecha", g->getPosicion().x - c.x - sc / 2,
                     g->getPosicion().y - c.y - g->getAlto() - sc - 6 + bob, sc, sc);
        }
    }

    // 10) proyectiles (piedras)
    for (const auto& pr : n.getProyectiles()) {
        const Vector2D p = pr->getPosicion();
        if (!visibleEnPantalla(c, p.x, p.y)) continue;
        Cmd& s = e.sprite("piedra", p.x - c.x - 12, p.y - c.y - 10, 24, 20);
        s.rot = t * 12.0; s.px = p.x - c.x; s.py = p.y - c.y;
    }

    // 11) jugador
    if (j && j->estaVivo() && !j->estaEscondido()) {
        if (const HojaSprites* h = rec.hoja(op.clavePersonaje)) {
            double tiempo = 0;
            const std::string anim = animacionJugador(*j, *h, tiempo, t);
            Cmd& s = pegarPersonaje(e, *h, celdaDe(*h, anim, tiempo), j->getPosicion(), c, !j->estaMirandoDerecha());
            if (n.jugadorInvulnerable()) s.opacidad = std::fmod(t, 0.2) < 0.1 ? 0.35 : 0.85;       // parpadeo tras una captura
        }
    }
    if (j && j->estaEscondido()) {                                                                // ojitos en la rendija del armario
        const Vector2D p = j->getPosicion();
        e.elipse(p.x - c.x - 6, p.y - c.y - 100, 3, 4, Color(255, 255, 255, 220));
        e.elipse(p.x - c.x + 6, p.y - c.y - 100, 3, 4, Color(255, 255, 255, 220));
    }

    // 12) puntería: trayectoria prevista y barra de carga
    if (n.estaApuntando() && j) {
        const auto& tr = n.trayectoria();
        for (std::size_t i = 0; i < tr.size(); ++i)
            e.elipse(tr[i].x - c.x, tr[i].y - c.y, 3.2, 3.2, Color(255, 255, 255, static_cast<int>(210 - 150.0 * i / std::max<std::size_t>(1, tr.size()))));
        const Vector2D p = j->getPosicion();
        const double bx = p.x - c.x - 30, by = p.y - c.y - j->getAlto() - 22;
        ui::barra(e, bx, by, 60, 9, n.cargaLanzamiento(), Color(255, 196, 61));
    }

    // 13) efectos de pantalla: alarma y captura
    if (n.alarmaActiva()) {
        const int a = 40 + static_cast<int>(40 * (0.5 + 0.5 * std::sin(t * 8.0)));
        const Color roj(255, 30, 30, a);
        e.rect(0, 0, Escena::ANCHO, 16, roj); e.rect(0, Escena::ALTO - 16, Escena::ANCHO, 16, roj);
        e.rect(0, 0, 16, Escena::ALTO, roj); e.rect(Escena::ANCHO - 16, 0, 16, Escena::ALTO, roj);
    }
    if (n.invulnerableRestante() > Const::INVULNERABILIDAD_TRAS_CAPTURA - 0.45)
        e.rect(0, 0, Escena::ANCHO, Escena::ALTO, Color(220, 20, 20, static_cast<int>(120 * (n.invulnerableRestante() - (Const::INVULNERABILIDAD_TRAS_CAPTURA - 0.45)) / 0.45)));

    // 14) depuración: cajas de colisión
    if (op.mostrarColisiones) dibujarColisiones(e, mapa, j, c);

    // 15) HUD
    dibujarHUD(e, n, rec, op);
}
