#include "RenderNivel2.h"
#include <algorithm>
#include <cmath>

namespace {
using namespace dib;
constexpr double W = Escena::ANCHO, H = Escena::ALTO;
constexpr double ANCHO_CAPA = 2560.0;          // ancho de las imágenes de parallax

// Capa de fondo que se desplaza 'desp' px: se pega en uno o dos pedazos para que se repita sin costura.
void capaParallax(Escena& e, const std::string& clave, double desp) {
    double x0 = std::fmod(desp, ANCHO_CAPA);
    if (x0 < 0) x0 += ANCHO_CAPA;
    const double primero = std::min(W, ANCHO_CAPA - x0);
    Cmd& a = e.sprite(clave, 0, 0, primero, H);
    a.sx = x0; a.sy = 0; a.sw = primero; a.sh = H;
    if (primero < W) {
        Cmd& b = e.sprite(clave, primero, 0, W - primero, H);
        b.sx = 0; b.sy = 0; b.sw = W - primero; b.sh = H;
    }
}

std::string animacionSoldado(const Soldado& s, double& tiempo, double t) {
    tiempo = t + s.getPosicion().x * 0.004;
    if (!s.estaVivo()) { tiempo = 10.0; return "muerte"; }               // queda tendido (último cuadro)
    if (s.estaAturdido()) return "herido";
    if (s.getEstado() == EstadoAnimacion::ATACAR && s.tiempoDesdeDisparo() < 0.45) {   // acaba de disparar o lanzar
        tiempo = s.tiempoDesdeDisparo();
        return s.getAccion() == AccionSoldado::LANZAR_GAS ? "lanzar" : "disparo";
    }
    return std::fabs(s.getVelocidad().x) > 5.0 ? "walk" : "idle";
}

// ---------------------------------------------------------------- HUD
void dibujarHUD(Escena& e, const NivelHuida& n, const OpcionesVista& op) {
    const Jugador* j = n.getJugador();
    const double t = n.tiempoMundo();
    const double tiempo = n.tiempoEmpleado();
    const bool record = tiempo <= Const::RECORD_NIVEL2_S;

    // --- reloj e impactos (arriba a la izquierda)
    ui::panel(e, 12, 12, 278, 86);
    e.texto(26, 18, "TIEMPO", 13, ui::TEXTO_SUAVE);
    e.texto(26, 32, ui::tiempoMMSS(tiempo), 36, ui::TEXTO, Alineacion::IZQ, true);
    e.texto(150, 18, "IMPACTOS", 13, ui::TEXTO_SUAVE);
    for (int i = 0; i < 3; ++i) {
        const double cx = 166 + i * 34, cy = 52;
        const bool golpe = i < n.getImpactos();
        e.elipse(cx, cy, 12, 12, golpe ? Color(60, 20, 20, 255) : Color(86, 200, 110, 255), Color(255, 255, 255, 200), 2);
        if (golpe) { e.linea(cx - 7, cy - 7, cx + 7, cy + 7, ui::ROJO, 3); e.linea(cx - 7, cy + 7, cx + 7, cy - 7, ui::ROJO, 3); }
    }
    e.texto(26, 74, record ? "Récord: llega antes de 1:00" : "3 impactos = sueltas la espada", 12,
            record ? ui::ACENTO : ui::TEXTO_SUAVE);

    // --- recorrido hasta el carro (arriba al centro): jugador, frente de soldados y meta
    {
        const double x0 = 400, w = 480, y = 22;
        ui::panel(e, x0 - 14, 12, w + 28, 54);
        e.rect(x0, y + 14, w, 8, Color(255, 255, 255, 50), Color(0, 0, 0, 0), 0, 4);
        if (n.progreso() > 0.01) e.rect(x0, y + 14, w * n.progreso(), 8, ui::VERDE, Color(0, 0, 0, 0), 0, 4);
        const double fx = std::clamp((n.getFrente() - Const::N2_SPAWN_X) / n.getDistanciaMeta(), 0.0, 1.0);
        if (fx > 0.01) e.rect(x0, y + 12, w * fx, 12, Color(235, 64, 52, 120), Color(0, 0, 0, 0), 0, 4);
        e.elipse(x0 + w * n.progreso(), y + 18, 8, 8, ui::ACENTO, Color(255, 255, 255), 2);
        e.sprite("meta", x0 + w - 6, y - 4, 16, 32);
        e.texto(x0, y - 6, "HUIDA", 12, ui::TEXTO_SUAVE);
        const double d = n.distanciaAlFrente();
        const bool cerca = d < 420.0;
        e.texto(x0 + w - 16, y - 6, cerca ? "¡Los soldados te alcanzan!" : ("Soldados a " + std::to_string(static_cast<int>(d / 100.0)) + " m"),
                12, cerca && std::fmod(t, 0.5) < 0.25 ? ui::ROJO : ui::TEXTO_SUAVE, Alineacion::DER, cerca);
        if (const Tramo* tr = n.tramoActual()) e.texto(x0 + w / 2, y + 26, tr->nombre, 13, ui::TEXTO, Alineacion::CENTRO, true);
    }

    // --- objetos (arriba a la derecha)
    {
        std::vector<std::pair<std::string, std::string>> fila;       // (imagen, texto)
        fila.push_back({"espada_bolivar", n.jugadorTieneEspada() ? "Espada" : "¡Perdida!"});
        if (j && j->cantidad(TipoItem::PASABOCAS) > 0) fila.push_back({"pasabocas", "x" + std::to_string(j->cantidad(TipoItem::PASABOCAS))});
        if (j && j->cantidad(TipoItem::PARAGUAS) > 0) fila.push_back({"paraguas_cerrado", "Paraguas"});
        if (j && j->cantidad(TipoItem::CAPA_ALUMINIO) > 0) fila.push_back({"capa_aluminio", "Capa"});
        const double w = 22 + 82.0 * fila.size();
        const double x0 = W - 12 - w;
        ui::panel(e, x0, 12, w, 70);
        e.texto(x0 + 12, 16, "OBJETOS", 12, ui::TEXTO_SUAVE);
        for (std::size_t i = 0; i < fila.size(); ++i) {
            const double ix = x0 + 12 + 82.0 * i;
            const auto [iw, ih] = tamImagen(fila[i].first);
            const double s = fila[i].first == "espada_bolivar" ? 0.5 : (fila[i].first == "paraguas_cerrado" ? 0.42 : 0.62);
            Cmd& sp = e.sprite(fila[i].first, ix + (74 - iw * s) / 2 - 8, 26 + (40 - ih * s) / 2 - 4, iw * s, ih * s);
            if (fila[i].first == "espada_bolivar" && !n.jugadorTieneEspada()) sp.opacidad = 0.3;
            const bool alerta = fila[i].first == "espada_bolivar" && !n.jugadorTieneEspada();
            e.texto(ix + 37, 56, fila[i].second, 14, alerta ? ui::ROJO : ui::TEXTO, Alineacion::CENTRO, alerta);
        }
    }

    // --- Comandante: fase y vida (debajo del recorrido) cuando empieza la pelea
    if (const Comandante* cmd = n.getComandante(); cmd && n.peleaIniciada()) {
        const double x0 = 470, y = 74;
        ui::panel(e, x0, y, 340, 44);
        const bool vencido = !cmd->estaVivo();
        e.texto(x0 + 14, y + 6, vencido ? "COMANDANTE: ¡VENCIDO!" : "COMANDANTE  ·  fase " + std::to_string(cmd->getFase()) + "/3", 15,
                vencido ? ui::VERDE : ui::ACENTO, Alineacion::IZQ, true);
        for (int i = 0; i < 3; ++i) {
            const bool lleno = i < cmd->getVida();
            e.rect(x0 + 14 + i * 36, y + 28, 30, 9, lleno ? ui::ROJO : Color(255, 255, 255, 40), Color(255, 255, 255, 120), 1, 3);
        }
        e.texto(x0 + 330, y + 24, "Cáele encima desde lo alto", 12, ui::TEXTO_SUAVE, Alineacion::DER);
    }

    // --- ayuda de controles (abajo a la derecha)
    const bool cartman = j && j->getTipo() == TipoPersonaje::CARTMAN;
    const std::string ayuda = std::string("Espacio: saltar (en el toldo, cuando se hunde)   S: agacharse   W en el aire: paraguas   Q: ") +
                              (cartman ? "papas" : "capa") + "   H: pista";
    e.rect(W - 14 - 760, 686, 760, 26, Color(12, 14, 28, 150), Color(0, 0, 0, 0), 0, 8);
    e.texto(W - 24, 691, ayuda, 13, Color(255, 255, 255, 200), Alineacion::DER);

    dibujarMensajes(e, n.mensajes(), op.pistaRestante > 0.0 ? n.pista() : std::string(), n.peleaIniciada() ? 128 : 80);
}
}  // namespace

// =============================================================================================
void dibujarNivel2(Escena& e, const NivelHuida& n, const Recursos& rec, const OpcionesVista& op) {
    e.limpiar();
    const Cam c{n.getCamara().getPosicion().x, n.getCamara().getPosicion().y};
    const double t = n.tiempoMundo();
    const Jugador* j = n.getJugador();
    const double calle = Const::N2_CALLE_Y;

    // 1) parallax: cielo (0,1) · montañas (0,25) · ciudad lejana (0,5)
    e.rect(0, 0, W, H, Color(150, 190, 220));
    for (const CapaParallax& capa : n.getCapas()) capaParallax(e, capa.imagen, capa.desplazamiento);

    // 2) tramos de calle activos (la cola de plantillas)
    for (const Tramo& tr : n.tramosVisibles()) {
        const double sx = tr.inicioX - c.x;
        if (sx > W || sx + tr.ancho < 0) continue;
        e.sprite(tr.archivo, sx, 0, tr.ancho, H);
    }

    // 3) meta y carro de escape
    if (visibleEnPantalla(c, n.getPosBandera().x, calle, 300)) {
        Cmd& b = pegarEnSuelo(e, "meta", n.getPosBandera(), c, 1.0);
        b.rot = 0.04 * std::sin(t * 3.0); b.px = n.getPosBandera().x - c.x; b.py = calle - c.y;
    }
    if (visibleEnPantalla(c, n.getPosCarro().x, calle, 300)) {
        Vector2D p = n.getPosCarro();
        p.y += 1.5 * std::sin(t * 18.0);                                                     // motor encendido
        pegarEnSuelo(e, "carro_escape", p, c, 1.0);
    }

    // 4) cajas, barricadas y toldos
    for (const Vector2D& p : n.getCajas())
        if (visibleEnPantalla(c, p.x, p.y)) pegarEnSuelo(e, "caja", p, c, 0.98);
    for (const Barricada* b : n.getBarricadas()) {
        const Vector2D p = b->getPosicion();
        if (!visibleEnPantalla(c, p.x, p.y)) continue;
        Cmd& s = pegarEnSuelo(e, "barricada", p, c, 1.0);
        if (b->estaDerribada()) {                                   // los sacos se caen hacia adelante y se desvanecen
            const double f = std::min(1.0, b->tiempoDerribada() / 0.5);
            s.rot = 1.2 * f; s.px = p.x - c.x + 70; s.py = p.y - c.y;
            s.opacidad = std::max(0.0, 1.0 - b->tiempoDerribada() / 1.5);
        }
    }
    for (const Toldo* tl : n.getToldos()) {
        const Rectangulo& s = tl->getSuperficie();
        const Vector2D pie(s.centro().x, calle);
        if (!visibleEnPantalla(c, pie.x, pie.y)) continue;
        const EstadoToldo ev = tl->estadoVisual();
        const std::string clave = ev == EstadoToldo::COMPRIMIDO ? "toldo_comprimido" : (ev == EstadoToldo::REBOTE ? "toldo_rebote" : "toldo_reposo");
        pegarEnSuelo(e, clave, pie, c, 1.0);
    }

    // 5) objetos recogibles
    for (const Item* it : n.getItems()) {
        if (!it->estaActivo()) continue;
        Vector2D p = it->getPosicion();
        if (!visibleEnPantalla(c, p.x, p.y)) continue;
        const double bob = 3.0 * std::sin(t * 3.0 + p.x * 0.01);
        std::string clave; double escala = 0.9;
        switch (it->getTipoItem()) {
            case TipoItem::PASABOCAS: clave = "pasabocas"; break;
            case TipoItem::PARAGUAS: clave = "paraguas_cerrado"; escala = 0.7; break;
            case TipoItem::ESPADA: clave = "espada_bolivar"; escala = 0.75; p.y -= 30; break;
            default: continue;
        }
        if (it->getTipoItem() == TipoItem::ESPADA) {               // brillo pulsante: hay que volver por ella
            const double pr = 30 + 5 * std::sin(t * 5.0);
            e.elipse(p.x - c.x, p.y - c.y - 14 + bob, pr, pr, Color(255, 214, 90, 70));
        }
        p.y += bob;
        pegarEnSuelo(e, clave, p, c, escala);
    }

    // 6) frente de soldados: una fila que marcha detrás del jugador
    if (const HojaSprites* hs = rec.hoja("soldado")) {
        const double fx = n.getFrente();
        if (fx > c.x - 260 && fx < c.x + W + 100) {
            for (int k = 0; k < 6; ++k) {
                const double x = fx - 18 - k * 46.0;
                if (x < c.x - 80) break;
                const CeldaSprite cel = celdaDe(*hs, "run", t + k * 0.13);
                Cmd& s = pegarPersonaje(e, *hs, cel, Vector2D(x, calle), c, false, ESCALA_PERSONAJE * (k % 2 ? 0.95 : 1.0));
                s.opacidad = k == 0 ? 1.0 : 0.9;
            }
            if (fx - c.x > 1.0) e.rect(0, 0, fx - c.x, H, Color(200, 30, 20, 26));
        } else if (n.distanciaAlFrente() < 700.0) {                // fuera de pantalla pero cerca: flecha de aviso
            const double a = 0.5 + 0.5 * std::sin(t * 10.0);
            e.poligono({{14, 360}, {46, 336}, {46, 384}}, Color(235, 64, 52, static_cast<int>(150 + 100 * a)));
            e.texto(54, 350, "¡Soldados!", 16, ui::ROJO, Alineacion::IZQ, true);
        }
    }

    // 7) soldados del tramo y Comandante
    if (const HojaSprites* hs = rec.hoja("soldado")) {
        for (const Soldado* s : n.soldados()) {
            if (!visibleEnPantalla(c, s->getPosicion().x, s->getPosicion().y)) continue;
            double tiempo = 0;
            const std::string anim = animacionSoldado(*s, tiempo, t);
            const bool bucle = anim != "muerte" && anim != "disparo" && anim != "lanzar";
            Cmd& sp = pegarPersonaje(e, *hs, celdaDe(*hs, anim, tiempo, bucle), s->getPosicion(), c, !s->estaMirandoDerecha());
            if (!s->estaVivo()) sp.opacidad = 0.85;
            if (s->estaAturdido() && s->estaVivo())                  // estrellitas de mareo
                for (int k = 0; k < 3; ++k) {
                    const double ang = t * 5.0 + k * 2.094;
                    e.elipse(s->getPosicion().x - c.x + 18 * std::cos(ang), s->getPosicion().y - c.y - s->getAlto() - 10 + 5 * std::sin(ang), 4, 4, ui::ACENTO);
                }
        }
    }
    if (const Comandante* cmd = n.getComandante()) {
        if (const HojaSprites* hc = rec.hoja("comandante"); hc && visibleEnPantalla(c, cmd->getPosicion().x, cmd->getPosicion().y)) {
            std::string anim = "idle";
            double tiempo = t;
            bool bucle = true;
            if (!cmd->estaVivo()) { anim = "muerte"; bucle = false; tiempo = 10.0; }
            else if (n.comandanteInvulnerable() > 0.0) anim = "herido";
            else if (n.tiempoDesdeOrden() < 1.0) anim = "ordenar";
            else if (cmd->getEstado() == EstadoAnimacion::ATACAR && cmd->tiempoDesdeDisparo() < 0.5) {
                anim = "granada"; bucle = false; tiempo = cmd->tiempoDesdeDisparo();
            }
            else if (n.peleaIniciada()) anim = "walk";
            Cmd& sp = pegarPersonaje(e, *hc, celdaDe(*hc, anim, tiempo, bucle), cmd->getPosicion(), c, !cmd->estaMirandoDerecha(),
                                     ESCALA_PERSONAJE * 1.08);
            if (n.comandanteInvulnerable() > 0.0) sp.opacidad = std::fmod(t, 0.16) < 0.08 ? 0.45 : 1.0;
        }
    }

    // 8) proyectiles: balas de goma, latas de gas (y su nube) y granadas
    for (const auto& pr : n.getProyectiles()) {
        const Vector2D p = pr->getPosicion();
        if (!visibleEnPantalla(c, p.x, p.y, 220)) continue;
        if (pr->getTipo() == TipoProyectil::BALA_GOMA) {
            const Vector2D v = pr->getVelocidad();
            Cmd& s = e.sprite("bala", p.x - c.x - 16, p.y - c.y - 13, 32, 16);
            s.rot = std::atan2(v.y, v.x); s.px = p.x - c.x; s.py = p.y - c.y - 5;
            continue;
        }
        const auto* pp = dynamic_cast<const ProyectilParabolico*>(pr.get());
        if (!pp) continue;
        if (pp->getTipoParabolico() == TipoProyectil::LATA_GAS) {
            if (pp->haExplotado()) {                                 // la nube crece y se desvanece
                const double te = pp->tiempoDesdeExplosion();
                const int fr = te < 0.25 ? 0 : (te < 0.6 ? 1 : 2);
                const double r = pp->getRadioEfecto() * (fr == 0 ? 0.7 : 1.15);
                Cmd& nube = e.sprite("nube_gas_" + std::to_string(fr), p.x - c.x - r * 1.4, p.y - c.y - r * 1.75, r * 2.8, r * 2.8);
                nube.opacidad = std::clamp(1.0 - (te - Const::GAS_DURACION + 0.8) / 0.8, 0.0, 0.9);
            } else {
                Cmd& s = e.sprite("lata_gas", p.x - c.x - 16, p.y - c.y - 26, 32, 32);
                s.rot = t * 9.0; s.px = p.x - c.x; s.py = p.y - c.y - 10;
            }
        } else if (pp->getTipoParabolico() == TipoProyectil::GRANADA && !pp->haExplotado()) {
            const bool chispa = pp->tiempoMecha() < 0.8 && std::fmod(t, 0.16) < 0.08;
            Cmd& s = e.sprite(chispa ? "granada_1" : "granada_0", p.x - c.x - 16, p.y - c.y - 28, 32, 32);
            s.rot = t * 7.0; s.px = p.x - c.x; s.py = p.y - c.y - 12;
            if (pp->estaEnReposo()) {                                // anillo de peligro donde va a explotar
                const double a = 0.5 + 0.5 * std::sin(t * 14.0);
                e.elipse(p.x - c.x, p.y - c.y - 6, pp->getRadioEfecto(), pp->getRadioEfecto() * 0.35, Color(255, 80, 40, 20),
                         Color(255, 80, 40, static_cast<int>(90 + 120 * a)), 2);
            }
        }
    }
    for (const auto& x : n.explosiones()) {                           // destello de granada
        const double f = x.edad / 0.6;
        e.elipse(x.pos.x - c.x, x.pos.y - c.y - 20, 40 + 100 * f, 40 + 100 * f, Color(255, 200, 80, static_cast<int>(200 * (1 - f))));
        e.elipse(x.pos.x - c.x, x.pos.y - c.y - 20, 20 + 50 * f, 20 + 50 * f, Color(255, 255, 230, static_cast<int>(230 * (1 - f))));
    }

    // 9) jugador (con la espada a la espalda y el paraguas abierto)
    if (j) {
        const HojaSprites* h = rec.hoja(op.clavePersonaje);
        const Vector2D p = j->getPosicion();
        const bool izq = !j->estaMirandoDerecha();
        if (n.jugadorTieneEspada()) {
            const double alto = j->getAlto();
            Cmd& s = e.sprite("espada_bolivar", p.x - c.x + (izq ? 6 : -50), p.y - c.y - alto * 0.78, 44, 22);
            s.rot = izq ? 0.9 : -0.9; s.px = p.x - c.x; s.py = p.y - c.y - alto * 0.6; s.espejo = izq;
        }
        if (h) {
            double tiempo = 0;
            const std::string anim = animacionJugador(*j, *h, tiempo, t);
            Cmd& s = pegarPersonaje(e, *h, celdaDe(*h, anim, tiempo), p, c, izq);
            if (n.getInvulnerabilidad() > 0.0) s.opacidad = std::fmod(t, 0.2) < 0.1 ? 0.35 : 0.85;
        }
        if (j->tieneParaguasAbierto())
            e.sprite("paraguas_abierto", p.x - c.x - 40, p.y - c.y - j->getAlto() - 62, 80, 80);
    }

    // 10) efectos de pantalla: gas (vista borrosa) y golpe
    if (j && j->estaConGas()) {
        e.rect(0, 0, W, H, Color(150, 175, 95, 70));
        for (int k = 0; k < 7; ++k) {                                // manchas de neblina que se mueven
            const double x = std::fmod(k * 223.0 + t * (30 + 9 * k), W + 300) - 150, y = 120 + 80 * k;
            e.elipse(x, y, 260, 140, Color(190, 205, 150, 45));
        }
    }
    if (n.getInvulnerabilidad() > Const::N2_INVULNERABILIDAD - 0.3)
        e.rect(0, 0, W, H, Color(220, 20, 20, static_cast<int>(110 * (n.getInvulnerabilidad() - (Const::N2_INVULNERABILIDAD - 0.3)) / 0.3)));

    // 11) depuración: colisiones (F2)
    if (op.mostrarColisiones) {
        dibujarColisiones(e, n.getMapa(), j, c);
        e.linea(n.getFrente() - c.x, 0, n.getFrente() - c.x, H, ui::ROJO, 2);
    }

    // 12) HUD
    dibujarHUD(e, n, op);
}
