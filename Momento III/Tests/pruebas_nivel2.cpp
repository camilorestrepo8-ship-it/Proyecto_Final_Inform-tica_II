// Pruebas del Nivel 2 jugable (cola de tramos, parallax, cámara con scroll, toldos, paraguas, balas, gas, agua,
// impactos y espada, frente de soldados, barricadas, Comandante, victoria y puntaje), de su dibujo y del flujo
// completo de la Aplicación (Nivel 1 → Nivel 2 → final) con la regla ORIGINAL del Easter egg. Sin framework externo.
// Salida: 0 si todo pasa, 1 si algo falla. Uso: pruebas_nivel2 [carpeta_assets]
#include <cmath>
#include <cstdio>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string>

#include "gui/Recursos.h"
#include "gui/RenderNivel2.h"
#include "juego/Aplicacion.h"
#include "niveles/Nivel.h"
#include "nucleo/Archivo.h"
#include "nucleo/ProgresoSecreto.h"
#include "personajes/Butters.h"
#include "personajes/Cartman.h"

#ifndef ASSETS_DIR
#define ASSETS_DIR "assets"
#endif

static int g_fallos = 0, g_checks = 0;
static std::string g_seccion;
#define CHECK(cond)                                                                                    \
    do {                                                                                               \
        ++g_checks;                                                                                    \
        if (!(cond)) { ++g_fallos; std::cout << "  FALLA [" << g_seccion << "] línea " << __LINE__ << ": " #cond "\n"; } \
    } while (0)
#define CHECK_NEAR(a, b, tol)                                                                          \
    do {                                                                                               \
        ++g_checks;                                                                                    \
        const double _a = (a), _b = (b);                                                               \
        if (!(std::fabs(_a - _b) <= (tol))) {                                                          \
            ++g_fallos;                                                                                \
            std::cout << "  FALLA [" << g_seccion << "] línea " << __LINE__ << ": " #a " = " << _a << " esperado " << _b << " (±" << (tol) << ")\n"; \
        }                                                                                              \
    } while (0)

static void seccion(const std::string& nombre, const std::function<void()>& f) {
    g_seccion = nombre;
    const int antes = g_fallos;
    f();
    std::cout << (g_fallos == antes ? "  ok   " : "  FALLO ") << nombre << "\n";
}

static std::string g_assets = ASSETS_DIR;
static std::string jsonNivel2() { return g_assets + "/json/nivel2_colisiones.json"; }
static const double DT = 1.0 / 120.0;

// Nivel 2 listo para probar. Por defecto sin ataques ni frente (físicas aisladas).
struct Fix {
    NivelHuida n;
    explicit Fix(bool cartman = true, bool enemigos = false, bool frente = false) {
        std::unique_ptr<Jugador> j;
        if (cartman) j = std::make_unique<Cartman>(Vector2D());
        else j = std::make_unique<Butters>(Vector2D());
        std::string err;
        const bool ok = n.inicializar(jsonNivel2(), std::move(j), &err);
        if (!ok) std::cout << "  no se pudo cargar el Nivel 2: " << err << "\n";
        n.setEnemigosActivos(enemigos);
        n.setFrenteActivo(frente);
    }
    Jugador& j() { return *n.getJugador(); }
    void avanzar(double s, const EntradaJugador& in = {}) { for (double t = 0; t < s; t += DT) n.actualizar(DT, in); }
    // Deja caer al jugador desde 'pies' hasta que toque algo (o pasen 3 s).
    void soltarEn(const Vector2D& pies) {
        n.teletransportarJugador(pies);
        for (int i = 0; i < 360 && !j().estaEnSuelo() && !n.toldoEnContacto(); ++i) n.actualizar(DT, {});
    }
};

// Rebota en el toldo que está en x (sale desde 'alto' px sobre la lona). saltoATiempo: salta en el punto más hundido.
// Devuelve la altura máxima (px sobre la calle) que alcanzó después del primer rebote.
static double rebote(Fix& f, double x, bool saltoATiempo) {
    f.n.teletransportarJugador({x, 400});
    bool contacto = false, solto = false;
    double yMin = 1e9;
    for (int i = 0; i < 120 * 5; ++i) {
        EntradaJugador in;
        if (const Toldo* t = f.n.toldoEnContacto()) {
            contacto = true;
            if (saltoATiempo && t->getResorte().velocidadActual() <= 0.0 && t->getResorte().elongacion() > 5.0) in.saltar = true;
        } else if (contacto) {
            solto = true;
        }
        f.n.actualizar(DT, in);
        if (solto) {
            yMin = std::min(yMin, f.j().getPosicion().y);
            if (f.j().getVelocidad().y > 0.0) break;                  // ya va bajando
        }
    }
    return Const::N2_CALLE_Y - yMin;
}

// ------------------------------------------------------------------------------------------
static void pruebasCargaYTramos() {
    seccion("Carga: 5 plantillas de tramo en cola, calle en y = 600, el jugador llega con la espada", [] {
        Fix f;
        const auto& vis = f.n.tramosVisibles();
        const auto& pend = f.n.tramosPendientes();
        CHECK(vis.size() + pend.size() == 5);
        CHECK(vis.size() == 2 && pend.size() == 3);                      // la pantalla inicial + la siguiente, ya cargada
        CHECK(vis.front().archivo == "tramo1_balcones" && vis.front().nombre == "Calle de los balcones");
        CHECK(pend.back().archivo == "tramo5_final" && pend.back().inicioX == 5120.0);
        CHECK(f.j().tieneEspada() && f.n.jugadorTieneEspada());
        CHECK_NEAR(f.j().getPosicion().y, 600.0, 1e-9);
        CHECK(f.n.getCamara().getModo() == ModoVista::SCROLL_HORIZONTAL);
        CHECK(f.n.getPapasTotales() == 2 && f.n.getToldos().size() == 3 && f.n.getBarricadas().size() == 2);
        int toldosTramo5 = 0;
        for (const Tramo& t : pend) if (t.plantilla == 4) toldosTramo5 = t.numToldos;
        CHECK(toldosTramo5 == 2);
    });
    seccion("Cola de tramos: entran antes de verse y se descartan al quedar atrás", [] {
        Fix f;
        f.n.teletransportarJugador({3000, 600});
        f.avanzar(0.2);
        CHECK(f.n.tramosDescartados() >= 1);                              // el tramo 1 ya salió de la cola
        CHECK(f.n.tramosVisibles().front().inicioX >= 1280.0);
        f.n.teletransportarJugador({5600, 600});
        f.avanzar(0.2);
        CHECK(f.n.tramosPendientes().empty());
        CHECK(f.n.tramoActual() && f.n.tramoActual()->plantilla == 4);
        CHECK(f.n.tramosDescartados() + static_cast<int>(f.n.tramosVisibles().size()) == 5);
    });
    seccion("Los enemigos aparecen con su tramo (el Comandante, solo en el último)", [] {
        Fix f;
        CHECK(f.n.getComandante() == nullptr);
        CHECK(f.n.soldados().size() == 4);                                 // tramos 1 y 2
        f.n.teletransportarJugador({4600, 410});
        f.avanzar(0.2);
        CHECK(f.n.getComandante() != nullptr && f.n.getComandante()->getFase() == 1);
    });
    seccion("Parallax: cada capa se desplaza a su fracción de la cámara", [] {
        Fix f;
        f.n.teletransportarJugador({2500, 600});
        f.avanzar(0.1);
        const double cx = f.n.getCamara().getPosicion().x;
        CHECK(cx > 1500.0);
        const auto& cs = f.n.getCapas();
        CHECK(cs.size() == 3);
        CHECK(cs[0].imagen == "capa0_cielo" && cs[1].imagen == "capa1_montanas" && cs[2].imagen == "capa2_ciudad_lejana");
        CHECK_NEAR(cs[0].desplazamiento, cx * 0.10, 1e-6);
        CHECK_NEAR(cs[1].desplazamiento, cx * 0.25, 1e-6);
        CHECK_NEAR(cs[2].desplazamiento, cx * 0.50, 1e-6);
        CHECK(cs[0].desplazamiento < cs[1].desplazamiento && cs[1].desplazamiento < cs[2].desplazamiento);   // lo lejano se mueve menos
    });
    seccion("Cámara: avanza con el jugador, nunca retrocede y no lo deja salir por la izquierda", [] {
        Fix f;
        EntradaJugador der; der.ejeX = 1; der.correr = true;
        f.avanzar(3.0, der);
        const double cx = f.n.getCamara().getPosicion().x;
        CHECK(cx > 100.0);
        EntradaJugador izq; izq.ejeX = -1; izq.correr = true;
        f.avanzar(4.0, izq);
        CHECK_NEAR(f.n.getCamara().getPosicion().x, cx, 1e-9);            // no retrocede
        CHECK(f.j().getPosicion().x >= cx + Const::N2_VENTANA_ATRAS + f.j().getAncho() / 2.0 - 1e-6);
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasFisica() {
    seccion("Toldos: k y b del JSON se escalan al modelo del juego", [] {
        Fix f;
        const MasaResorte& r = f.n.getToldos().front()->getResorte();
        CHECK_NEAR(r.k(), Const::TOLDO_K_JUEGO, 1e-9);
        CHECK_NEAR(r.b(), Const::TOLDO_B_JUEGO, 1e-9);
    });
    seccion("Toldos: el rebote solo es bajo; saltar en el punto más hundido lanza mucho más alto", [] {
        for (int quien = 0; quien < 2; ++quien) {
            Fix a(quien == 0), b(quien == 0);
            const double solo = rebote(a, 410, false), aTiempo = rebote(b, 410, true);
            CHECK(solo > 74.0 + 20.0);                                    // sí rebota por encima de la lona
            CHECK(aTiempo > solo + 120.0);
            CHECK(aTiempo >= Const::PISOTON_ALTURA_MIN);                  // con eso alcanza para el pisotón al Comandante
            CHECK(aTiempo > (quien == 0 ? 160.0 : 200.0));                // más alto que su salto normal
        }
    });
    seccion("Paraguas: se recoge y frena la caída; Butters cae más lento (v_max = m·g/b)", [] {
        for (int quien = 0; quien < 2; ++quien) {
            Fix f(quien == 0);
            f.n.teletransportarJugador({1680, 368});                      // tejado del paraguas
            f.avanzar(0.3);
            CHECK(f.j().cantidad(TipoItem::PARAGUAS) == 1);
            f.n.teletransportarJugador({1700, 40});
            EntradaJugador w; w.arriba = true;
            f.avanzar(0.9, w);
            CHECK(f.j().tieneParaguasAbierto());
            const double vmax = f.j().getMasa() * Const::G / Const::COEF_PARAGUAS_B;
            CHECK(f.j().getVelocidad().y <= vmax + 1.0);
            CHECK_NEAR(f.j().getVelocidad().y, vmax, vmax * 0.08);
        }
        Cartman c({0, 0}); Butters b({0, 0});
        CHECK(b.velocidadTerminalParaguas() < c.velocidadTerminalParaguas());
    });
    seccion("Caja suelta: Cartman (salto 160 px) sube por la escalera de cajas del tramo 2 sin usar el toldo", [] {
        Fix f(true);
        f.n.teletransportarJugador({1250, 600});
        EntradaJugador der; der.ejeX = 1;
        bool subio = false;
        for (int i = 0; i < 120 * 6 && !subio; ++i) {
            EntradaJugador in = der;
            const Vector2D p = f.j().getPosicion();
            if (f.j().estaEnSuelo() && f.n.getMapa().chocaSolido(Rectangulo(p.x + 30, p.y - 60, 20, 50))) in.saltar = true;
            f.n.actualizar(DT, in);
            subio = f.j().getPosicion().x > 1580.0;
        }
        CHECK(subio);
    });
    seccion("Barricada: bloquea el paso; Cartman fortachón la derriba, Butters no", [] {
        Fix fb(false);
        fb.n.teletransportarJugador({760, 600});
        EntradaJugador der; der.ejeX = 1;
        fb.avanzar(1.5, der);
        const Barricada* b = fb.n.getBarricadas().front();
        CHECK(fb.j().getPosicion().x < b->getCaja().x);                  // se queda delante
        EntradaJugador e; e.interactuar = true;
        fb.n.actualizar(DT, e);
        CHECK(!b->estaDerribada());

        Fix fc(true);
        fc.n.teletransportarJugador({760, 600});
        fc.j().agregarItem(TipoItem::PASABOCAS);
        EntradaJugador q; q.habilidad = true;
        fc.n.actualizar(DT, q);
        CHECK(dynamic_cast<Cartman&>(fc.j()).estaFortachon());
        fc.avanzar(1.5, der);
        const Barricada* bc = fc.n.getBarricadas().front();
        CHECK(bc->estaDerribada());
        CHECK(fc.j().getPosicion().x > bc->getPosicion().x);             // pasó por donde estaba
    });
    seccion("Agua: caer al caño cuesta un impacto y devuelve al último punto seguro", [] {
        Fix f;
        f.n.teletransportarJugador({1500, 440});
        f.avanzar(1.5);                                                    // guarda un punto seguro sobre las cajas
        f.n.teletransportarJugador({1920, 690});                           // dentro del agua del caño
        f.avanzar(0.05);
        CHECK(f.n.getImpactos() == 1);
        CHECK(f.n.getMapa().aguaEn(f.j().getCaja()) == nullptr);
        CHECK(f.j().estaEnSuelo() && f.n.getInvulnerabilidad() > 0.0);
        CHECK(f.j().getPosicion().x < 1860.0);
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasEnemigos() {
    seccion("Balas de goma: rectas a la altura del jugador; agachado pasan por encima", [] {
        // soldado de la calle en x = 2160 («disparar»); el jugador a su derecha, en la calle
        auto probar = [](bool agachado) {
            Fix f(true, /*enemigos=*/true);
            f.n.teletransportarJugador({2420, 600});
            f.avanzar(0.2);
            EntradaJugador in; in.abajo = agachado;
            bool vioBalaRecta = false;
            for (int i = 0; i < 120 * 5; ++i) {
                f.n.actualizar(DT, in);
                for (const auto& pr : f.n.getProyectiles())
                    if (pr->getTipo() == TipoProyectil::BALA_GOMA && std::fabs(pr->getVelocidad().y) < 1e-9) vioBalaRecta = true;
            }
            CHECK(vioBalaRecta);
            return f.n.getImpactos() + 3 * f.n.vecesSoltoEspada();
        };
        CHECK(probar(false) >= 1);
        CHECK(probar(true) == 0);
    });
    seccion("Latas de gas: tiro parabólico; la nube frena al 50 % y nubla la vista 3 s", [] {
        Fix f(true, true);
        f.n.teletransportarJugador({900, 600});                            // el soldado de x = 1100 lanza gas
        bool vioLata = false, gaseado = false;
        for (int i = 0; i < 120 * 6 && !gaseado; ++i) {
            f.n.actualizar(DT, {});
            for (const auto& pr : f.n.getProyectiles()) if (pr->getTipo() == TipoProyectil::LATA_GAS) vioLata = true;
            gaseado = f.j().estaConGas();
        }
        CHECK(vioLata && gaseado);
        CHECK_NEAR(f.j().multiplicadorVelocidad(), Const::GAS_FACTOR_VELOCIDAD, 1e-9);
        Escena e; Recursos rec; rec.cargar(g_assets);
        OpcionesVista op; dibujarNivel2(e, f.n, rec, op);
        bool overlay = false;
        for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::RECT && c.w >= 1280 && c.relleno.r == 150 && c.relleno.g == 175) overlay = true;
        CHECK(overlay);                                                    // vista borrosa (capa verdosa)
    });
    seccion("Tres impactos: se suelta la espada adelante; sin ella no se gana; se recupera", [] {
        Fix f;
        f.n.teletransportarJugador({4300, 600});
        f.avanzar(1.5);                                                    // punto seguro en la calle de la obra
        for (int i = 0; i < 3; ++i) { f.n.teletransportarJugador({4560, 650}); f.avanzar(0.05); f.avanzar(2.6); }
        CHECK(!f.j().tieneEspada() && f.n.vecesSoltoEspada() == 1 && f.n.getImpactos() == 0);
        const Item* espada = nullptr;
        for (const Item* it : f.n.getItems()) if (it->estaActivo() && it->getTipoItem() == TipoItem::ESPADA) espada = it;
        CHECK(espada != nullptr);
        if (espada) {
            CHECK(espada->getPosicion().x > f.j().getPosicion().x);       // un poco más adelante…
            CHECK_NEAR(espada->getPosicion().y, f.j().getPosicion().y, 1e-6);   // …en el mismo piso
        }
        if (espada) { f.n.teletransportarJugador(espada->getPosicion()); f.avanzar(0.1); }
        CHECK(f.j().tieneEspada());
    });
    seccion("Meta: sin la espada el carro no arranca", [] {
        Fix f;
        f.j().consumir(TipoItem::ESPADA);
        f.n.teletransportarJugador({6200, 600});
        f.avanzar(0.2);
        CHECK(!f.n.terminado());
        bool aviso = false;
        for (const auto& m : f.n.mensajes()) if (m.texto.find("espada") != std::string::npos) aviso = true;
        CHECK(aviso);
    });
    seccion("Frente de soldados: acelera, no se queda atrás de la pantalla y atrapa al que se detiene", [] {
        Fix f(true, false, /*frente=*/true);
        const double v0 = f.n.getVelocidadFrente();
        f.avanzar(10.0);
        CHECK(f.n.getVelocidadFrente() > v0);
        CHECK(f.n.getVelocidadFrente() <= Const::N2_FRENTE_VEL_MAX + 1e-9);
        CHECK(f.n.getFrente() >= f.n.getCamara().getPosicion().x - Const::N2_FRENTE_RETRASO_MAX - 1e-6);
        f.avanzar(40.0);
        CHECK(f.n.terminado() && !f.n.esVictoria() && f.n.getEstado() == EstadoNivel2::DERROTA_FRENTE);
        CHECK(f.n.razonDerrota().find("frente") != std::string::npos);
    });
    seccion("Plazoleta del Comandante: el frente se detiene en la entrada", [] {
        Fix f(true, false, true);
        f.n.teletransportarJugador({5400, 600});
        f.avanzar(1.0);
        CHECK(f.n.peleaIniciada());
        f.n.setFrente(5000.0);
        f.avanzar(20.0);
        CHECK(!f.n.terminado());
        CHECK(f.n.getFrente() <= Const::N2_ARENA_X - 280.0 + 1e-6);
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasComandante() {
    seccion("Comandante: un salto normal encima no le hace nada", [] {
        Fix f;
        f.n.teletransportarJugador({5300, 600});
        f.avanzar(0.5);
        const Comandante* c = f.n.getComandante();
        CHECK(c != nullptr && f.n.peleaIniciada());
        if (!c) return;
        f.n.teletransportarJugador({c->getPosicion().x, 470});            // cae desde muy poco
        f.avanzar(0.6);
        CHECK(c->getFase() == 1 && c->getVida() == 3);
    });
    seccion("Comandante: tres caídas desde lo alto lo vencen; fases, refuerzos e invulnerabilidad", [] {
        Fix f;
        f.n.teletransportarJugador({5300, 600});
        f.avanzar(0.3);
        const Comandante* c = f.n.getComandante();
        if (!c) { CHECK(false); return; }
        const std::size_t soldadosAntes = f.n.soldados().size();
        f.n.teletransportarJugador({c->getPosicion().x, 200});
        f.avanzar(1.0);
        CHECK(c->getFase() == 2 && c->getVida() == 2);
        CHECK(f.n.comandanteInvulnerable() > 0.0);
        f.n.setEnemigosActivos(true);
        f.avanzar(0.05);
        CHECK(f.n.soldados().size() == soldadosAntes + 2);                 // llamó a dos refuerzos
        CHECK(f.n.tiempoDesdeOrden() < 0.5);
        f.n.setEnemigosActivos(false);
        f.n.teletransportarJugador({c->getPosicion().x, 200});            // todavía invulnerable: no cuenta
        f.avanzar(0.3);
        f.avanzar(Const::COMANDANTE_INVULNERABLE_S);
        f.n.teletransportarJugador({c->getPosicion().x, 200});
        f.avanzar(1.0);
        CHECK(c->getFase() == 3);
        f.avanzar(Const::COMANDANTE_INVULNERABLE_S);
        f.n.teletransportarJugador({c->getPosicion().x, 200});
        f.avanzar(1.0);
        CHECK(!c->estaVivo());
    });
    seccion("Granadas: el Comandante las lanza y su explosión cuesta un impacto y aturde", [] {
        Fix f(true, true);
        f.n.teletransportarJugador({5300, 600});
        bool vioGranada = false, golpe = false;
        for (int i = 0; i < 120 * 15 && !golpe; ++i) {
            f.n.actualizar(DT, {});
            for (const auto& pr : f.n.getProyectiles()) if (pr->getTipo() == TipoProyectil::GRANADA) vioGranada = true;
            golpe = f.j().estaAturdido();
        }
        CHECK(vioGranada);
        CHECK(golpe && (f.n.getImpactos() >= 1 || f.n.vecesSoltoEspada() >= 1));
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasVictoriaYDibujo() {
    seccion("Victoria: tocar el carro con la espada; puntaje y récord para el Easter egg", [] {
        Fix f;
        f.j().agregarItem(TipoItem::PASABOCAS);                            // (no cuenta: solo cuentan las recogidas)
        f.n.teletransportarJugador({170, 410});                            // papas del balcón
        f.avanzar(0.3);
        CHECK(f.n.getPapasRecogidas() == 1);
        f.n.teletransportarJugador({6200, 600});
        f.avanzar(0.2);
        CHECK(f.n.terminado() && f.n.esVictoria() && f.n.estaCompletado());
        const DesglosePuntaje2& p = f.n.puntaje();
        CHECK(p.base == Const::N2_PUNTOS_BASE && p.espada == Const::N2_PUNTOS_ESPADA);
        CHECK(p.papas == Const::N2_PUNTOS_PAPAS && p.comandante == 0);
        CHECK(p.tiempo == static_cast<int>(Const::N2_TIEMPO_REFERENCIA_S - f.n.tiempoEmpleado()) * Const::N2_PUNTOS_POR_SEGUNDO);
        CHECK(p.total == p.base + p.tiempo + p.espada + p.papas + p.comandante + p.comandanteRapido);
        CHECK(f.n.resultado().esRecord);                                   // < 60 s
    });
    seccion("Dibujo: parallax, tramos, enemigos y HUD sin pedir imágenes inexistentes", [] {
        Recursos rec; std::string err;
        CHECK(rec.cargar(g_assets, &err));
        Fix f(false, true, true);
        OpcionesVista op; op.clavePersonaje = "butters"; op.mostrarColisiones = true; op.pistaRestante = 3.0;
        std::set<std::string> claves;
        Escena e;
        auto foto = [&] {
            dibujarNivel2(e, f.n, rec, op);
            CHECK(!e.cmds.empty());
            for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::SPRITE) claves.insert(c.clave);
        };
        f.avanzar(1.0); foto();
        f.n.teletransportarJugador({1050, 600}); f.avanzar(2.0); foto();
        f.n.teletransportarJugador({4500, 410}); f.n.setFrente(4300); f.avanzar(0.2); foto();
        f.n.teletransportarJugador({5300, 600}); f.avanzar(3.0); foto();
        for (const char* k : {"capa0_cielo", "capa1_montanas", "capa2_ciudad_lejana", "tramo1_balcones", "soldado", "butters",
                                     "comandante", "toldo_reposo", "barricada", "espada_bolivar"})
            CHECK(claves.count(k) == 1);
        for (const std::string& k : claves) CHECK(!rec.rutaImagen(k).empty());
        bool hud = false;
        for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::TEXTO && c.texto == "IMPACTOS") hud = true;
        CHECK(hud);
    });
}

// ------------------------------------------------------------------------------------------
static void pulsar(Aplicacion& a, Tecla t) { a.teclaPresionada(t); a.teclaSoltada(t); }
static void correr(Aplicacion& a, double s) { for (double t = 0; t < s; t += 1.0 / 60) a.actualizar(1.0 / 60); }

static void pruebasAplicacion() {
    const ModoEasterEgg modoAntes = ProgresoSecreto::modo();
    seccion("La regla ORIGINAL del Easter egg es la activa por defecto", [] {
        CHECK(Const::MODO_EASTER_EGG_POR_DEFECTO == Const::MODO_EASTER_EGG_ORIGINAL);
    });
    ProgresoSecreto::setModo(ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO);

    seccion("Partida completa: Nivel 1 → «Ir al Nivel 2» → final; los puntajes se suman", [] {
        Aplicacion app(g_assets, "");
        CHECK(app.iniciar());
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);             // Jugar → Cartman
        CHECK(app.numeroNivel() == 1);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA);
        correr(app, 2.0);
        CHECK(app.estado() == EstadoJuego::VICTORIA && !app.gestor().getProgreso().dictadorDesbloqueado());
        CHECK(app.gestor().getNivelActual() == 2);
        const int pts1 = app.gestor().getPuntaje();
        CHECK(pts1 > 0);
        pulsar(app, Tecla::ACEPTAR);                                           // «Ir al Nivel 2»
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.numeroNivel() == 2 && app.nivel2() != nullptr);
        CHECK(app.nivel2()->getJugador()->tieneEspada());
        app.teclaPresionada(Tecla::DERECHA); correr(app, 1.0); app.teclaSoltada(Tecla::DERECHA);
        CHECK(app.nivel2()->getJugador()->getPosicion().x > Const::N2_SPAWN_X + 100);
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::VICTORIA);
        correr(app, 2.0);
        CHECK(app.estado() == EstadoJuego::VICTORIA && app.numeroNivel() == 2);
        CHECK(app.gestor().getPuntaje() == pts1 + app.nivel2()->puntaje().total);
        // los dos niveles en tiempo récord, en la misma partida → se desbloquea, con aviso en la pantalla final
        CHECK(app.gestor().getProgreso().dictadorDesbloqueado() && app.avisoDesbloqueoVisible());
        Escena e; app.dibujar(e);
        bool titulo = false;
        for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::TEXTO && c.texto.find("ESCAPARON") != std::string::npos) titulo = true;
        CHECK(titulo);
        pulsar(app, Tecla::ACEPTAR);                                           // «Jugar de nuevo» → Nivel 1, partida nueva
        CHECK(app.numeroNivel() == 1 && app.gestor().getPuntaje() == 0 && app.gestor().getNivelActual() == 1);
    });
    seccion("Easter egg ORIGINAL: Nivel 2 fuera de récord no desbloquea", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA); correr(app, 2.0);
        pulsar(app, Tecla::ACEPTAR);
        app.nivel2()->getReloj().actualizar(Const::RECORD_NIVEL2_S + 5.0);   // tardó más de 1:00
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::VICTORIA); correr(app, 2.0);
        CHECK(app.estado() == EstadoJuego::VICTORIA && app.numeroNivel() == 2);
        CHECK(!app.gestor().getProgreso().dictadorDesbloqueado() && !app.avisoDesbloqueoVisible());
    });
    seccion("Derrota en el Nivel 2: «Reintentar» repite solo la huida y conserva el Nivel 1 de la partida", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA); correr(app, 2.0);
        pulsar(app, Tecla::ACEPTAR);
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::DERROTA_FRENTE); correr(app, 2.0);
        CHECK(app.estado() == EstadoJuego::DERROTA);
        pulsar(app, Tecla::ACEPTAR);                                           // Reintentar
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.numeroNivel() == 2);
        CHECK(app.gestor().getProgreso().resultadoActual(1).completado);
        // pausa → «Reiniciar el nivel» también repite el Nivel 2
        pulsar(app, Tecla::PAUSA); pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ACEPTAR);
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.numeroNivel() == 2);
        // y ahora sí, en récord → desbloquea (el Nivel 1 de esta partida también fue récord)
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::VICTORIA); correr(app, 2.0);
        CHECK(app.gestor().getProgreso().dictadorDesbloqueado());
    });
    seccion("El atuendo secreto también se usa en el Nivel 2", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        app.gestor().getProgreso().iniciarPartida();
        app.gestor().getProgreso().registrarNivel(1, true, 60);
        app.gestor().getProgreso().registrarNivel(2, true, 40);
        CHECK(app.gestor().getProgreso().dictadorDesbloqueado());
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::SKIN);                 // selección: T
        pulsar(app, Tecla::ACEPTAR);
        CHECK(app.claveSprite() == "cartman_dictador");
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA); correr(app, 2.0);
        pulsar(app, Tecla::ACEPTAR);
        Cartman* c = dynamic_cast<Cartman*>(app.nivel2()->getJugador());
        CHECK(c && c->claveSprite() == "cartman_dictador");
    });
    ProgresoSecreto::setModo(modoAntes);
}

// ------------------------------------------------------------------------------------------
// Rutas con tildes y ñ (en Windows std::ifstream con texto UTF-8 no las encontraba: «Falta la imagen…»).
static void pruebasRutasConTildes() {
    seccion("Rutas con tildes y ñ: recursos, mapas y progreso se abren con rutaArchivo()", [] {
        namespace fs = std::filesystem;
        const std::string base = (fs::temp_directory_path() / "espada_prueba").string() + "/Informática_Año";
        std::error_code ec;
        fs::remove_all(rutaArchivo(base), ec);
        fs::create_directories(rutaArchivo(base), ec);
        CHECK(!ec);
        const std::string assets = base + "/assets";
        fs::create_directory_symlink(fs::absolute(rutaArchivo(g_assets)), rutaArchivo(assets), ec);
        CHECK(!ec);
        CHECK(existeArchivo(assets + "/nivel1/fondo_nivel1_completo.png"));
        Recursos rec; std::string err;
        CHECK(rec.cargar(assets, &err));
        CHECK(!Json::desdeArchivo(assets + "/json/nivel2_colisiones.json", &err).esNulo());
        // el progreso del Easter egg también se guarda y se lee en una carpeta con tilde
        const std::string progreso = base + "/progreso_señal.txt";
        {
            Aplicacion app(assets, progreso);
            CHECK(app.iniciar());
            pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);                      // Jugar → Cartman
            app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA); correr(app, 2.0);
            pulsar(app, Tecla::ACEPTAR);                                                   // Ir al Nivel 2
            app.nivel2()->forzarFinParaPruebas(EstadoNivel2::VICTORIA); correr(app, 2.0);  // récord → desbloquea y guarda
            CHECK(app.gestor().getProgreso().dictadorDesbloqueado());
        }
        CHECK(existeArchivo(progreso));
        {
            Aplicacion otra(assets, progreso);                                             // lo vuelve a leer del disco
            CHECK(otra.iniciar());
            CHECK(otra.gestor().getProgreso().dictadorDesbloqueado());
        }
        fs::remove_all(rutaArchivo(base), ec);
    });
}

int main(int argc, char** argv) {
    if (argc > 1) g_assets = argv[1];
    std::cout << "Pruebas del Nivel 2 jugable (assets: " << g_assets << ")\n";
    std::cout << "[Carga, tramos y cámara]\n";     pruebasCargaYTramos();
    std::cout << "[Físicas]\n";                    pruebasFisica();
    std::cout << "[Soldados, gas, impactos y frente]\n"; pruebasEnemigos();
    std::cout << "[Comandante]\n";                 pruebasComandante();
    std::cout << "[Victoria y dibujo]\n";          pruebasVictoriaYDibujo();
    std::cout << "[Aplicación]\n";                 pruebasAplicacion();
    std::cout << "[Rutas con tildes]\n";           pruebasRutasConTildes();
    std::cout << "\n" << g_checks << " verificaciones, " << g_fallos << " fallos\n";
    return g_fallos == 0 ? 0 : 1;
}
