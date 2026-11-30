// Pruebas del Nivel 1 jugable (mapa, físicas del jugador, objetos, guardias con agente, alarma, capturas, puntaje),
// de la capa de dibujo y de la Aplicación (menús, Easter egg, progreso). Sin framework externo.
// Salida: 0 si todo pasa, 1 si algo falla. Uso: pruebas_nivel1 [carpeta_assets]
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>

#include "gui/Animador.h"
#include "gui/Dibujo.h"
#include "gui/Recursos.h"
#include "gui/RenderNivel1.h"
#include "juego/Aplicacion.h"
#include "niveles/Nivel.h"
#include "nucleo/Json.h"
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
static std::string jsonNivel() { return g_assets + "/json/nivel1_colisiones.json"; }
static const double DT = 1.0 / 120.0;

// Nivel listo para probar. guardias=false: los guardias existen pero no se actualizan (físicas aisladas).
struct Fix {
    MemoriaAgente mem;
    NivelInfiltracion n;
    Jugador* j = nullptr;
    explicit Fix(bool cartman = true, bool guardias = false) {
        std::unique_ptr<Jugador> p;
        if (cartman) p = std::make_unique<Cartman>(Vector2D(0, 0)); else p = std::make_unique<Butters>(Vector2D(0, 0));
        j = p.get();
        std::string err;
        const bool ok = n.inicializar(jsonNivel(), std::move(p), &mem, &err);
        if (!ok) { std::cout << "  NO CARGÓ el nivel: " << err << "\n"; ++g_fallos; }
        n.setGuardiasActivos(guardias);
    }
    void avanzar(double seg, EntradaJugador in = {}) { for (double t = 0; t < seg; t += DT) n.actualizar(DT, in); }
    void pulso(EntradaJugador in) { n.actualizar(DT, in); }
    void ir(double x, double y, double espera = 0.3) { n.teletransportarJugador({x, y}); avanzar(espera); }
    Vector2D pos() const { return j->getPosicion(); }
    void salirDelArmario() { if (j->estaEscondido()) { EntradaJugador e; e.interactuar = true; pulso(e); } }
};
static EntradaJugador teclas(double eje, bool correr = false, bool saltar = false) { EntradaJugador e; e.ejeX = eje; e.correr = correr; e.saltar = saltar; return e; }

// ---------------------------------------------------------------------------------------------------
static void pruebasJson() {
    seccion("Json: valores, anidación, escapes y valores por defecto", [] {
        std::string err;
        Json j = Json::parsear(R"({"a":1.5,"b":[1,2,{"c":"x\"y"}],"t":true,"n":null,"neg":-3})", &err);
        CHECK(err.empty());
        CHECK_NEAR(j["a"].num(), 1.5, 1e-12);
        CHECK(j["b"].tam() == 3 && j["b"].esArreglo());
        CHECK(j["b"][2]["c"].texto() == "x\"y");
        CHECK(j["t"].booleano() && j["n"].esNulo());
        CHECK(j["neg"].entero() == -3);
        CHECK_NEAR(j["no_existe"].num(7.0), 7.0, 1e-12);                   // acceso seguro: nunca falla
        CHECK(j["no_existe"]["otra"][5]["mas"].esNulo());
        CHECK(!j.tiene("zzz") && j.tiene("a"));
    });
    seccion("Json: entradas inválidas informan el error", [] {
        std::string err;
        Json j = Json::parsear("{\"a\":", &err);
        CHECK(!err.empty() && j.esNulo());
        err.clear();
        Json k = Json::desdeArchivo("/ruta/que/no/existe.json", &err);
        CHECK(!err.empty() && k.esNulo());
    });
}

static void pruebasMapa() {
    MapaCuadricula m;
    std::string err;
    CHECK(m.cargar(jsonNivel(), &err));
    seccion("Mapa: tamaño, salas y zonas del JSON", [&] {
        CHECK_NEAR(m.anchoPx(), 5120, 1e-9); CHECK_NEAR(m.altoPx(), 1440, 1e-9);
        CHECK(m.salas().size() == 8);
        CHECK(m.zona("salida_porton") && m.zona("salida_porton")->requiere == "espada");
        CHECK(m.zona("claraboya") && m.zona("escotilla") && m.zona("puerta_principal"));
        CHECK(m.buscarColision("puerta con llave") != nullptr);
        CHECK(m.salaEn({3000, 500}) && m.salaEn({3000, 500})->nombre == "Biblioteca");
    });
    seccion("Mapa: soporte bajo los pies (suelo, plataformas de una vía, escalera)", [&] {
        Soporte s = m.soporteBajoPies(250, 270, 1360);
        CHECK(s.hay && std::fabs(s.y - 1360) < 1e-9 && s.tipo == TipoTile::SOLIDO);
        Soporte r = m.soporteBajoPies(250, 270, 1215);                  // sobre la rama (plataforma a y = 1220)
        CHECK(r.hay && std::fabs(r.y - 1220) < 1e-9 && r.tipo == TipoTile::PLATAFORMA);
        Soporte d = m.soporteBajoPies(250, 270, 1240);                  // por debajo de la rama: la atraviesa y cae al suelo
        CHECK(d.hay && std::fabs(d.y - 1360) < 1e-9);
        CHECK(m.escaleraEn(3640, 1000) != nullptr);
        CHECK(m.escaleraEn(3000, 1000) == nullptr);
    });
    seccion("Mapa: colisiones sólidas (fuente, torre, plataformas no cuentan)", [&] {
        CHECK(m.chocaSolido(Rectangulo(600, 1300, 40, 60)) != nullptr);       // fuente
        CHECK(m.chocaSolido(Rectangulo(1120, 1100, 40, 80)) != nullptr);      // torre del reflector
        CHECK(m.chocaSolido(Rectangulo(250, 1160, 40, 60)) == nullptr);       // aire junto a una rama (solo plataforma)
        CHECK(m.chocaSolido(Rectangulo(300, 1000, 40, 60)) == nullptr);
    });
    seccion("Mapa: línea de visión (muros y pisos la cortan)", [&] {
        CHECK(m.lineaDeVision({300, 1300}, {500, 1300}));
        CHECK(!m.lineaDeVision({1050, 1300}, {1250, 1300}));              // la torre estorba
        CHECK(!m.lineaDeVision({3000, 500}, {3000, 900}));                // el piso entre la biblioteca y el comedor
        CHECK(m.lineaDeVision({2700, 600}, {2800, 560}));
    });
    seccion("Mapa: cuartos oscuros (el guardia ve a la mitad)", [&] {
        CHECK(m.esOscura({3000, 500}));                                    // biblioteca
        CHECK(!m.esOscura({500, 1300}));                                   // jardín
    });
    seccion("Mapa: BFS de los guardias", [&] {
        auto r = m.buscarRuta({1420, 1360}, {2460, 1360});
        CHECK(!r.empty());
        CHECK(r.empty() || r.back().distancia({2460, 1360}) < 45.0);
        CHECK(m.buscarRuta({1420, 1360}, {1420, 1360}).size() <= 2);
        bool hay = false;
        const Vector2D p = m.puntoCaminableCercano({3000, 690}, &hay);     // dentro del piso de la biblioteca → sube hasta el suelo
        CHECK(hay && m.chocaSolido(Rectangulo(p.x - 10, p.y - 40, 20, 39)) == nullptr);
        CHECK_NEAR(p.y, 640, 41);
        // los obstáculos bajos (fuente, macetas) no frenan a los guardias: pasan «por detrás»
        auto r2 = m.buscarRuta({250, 1360}, {1080, 1360});
        CHECK(!r2.empty() && r2.back().distancia({1080, 1360}) < 45.0);
    });
}

static void pruebasFisicaJugador() {
    seccion("Jugador: aparece en el suelo y camina con aceleración", [] {
        Fix f;
        CHECK_NEAR(f.pos().x, 260, 1e-6); CHECK_NEAR(f.pos().y, 1360, 1e-6);
        f.avanzar(0.5, teclas(1));
        const double dx = f.pos().x - 260;
        CHECK(dx > 30 && dx <= 75.5);                                      // ≤ 150 px/s · 0,5 s
        CHECK(f.j->estaEnSuelo());
    });
    seccion("Jugador: choca con la fuente y no la atraviesa", [] {
        Fix f;
        f.avanzar(6.0, teclas(1));
        CHECK_NEAR(f.pos().x, 552 - f.j->getAncho() / 2.0, 1.0);
        CHECK_NEAR(f.pos().y, 1360, 1e-6);
    });
    seccion("Salto: Cartman ≈ 160 px, Butters ≈ 200 px (h = v²/2g)", [] {
        for (bool cartman : {true, false}) {
            Fix f(cartman);
            f.pulso(teclas(0, false, true));
            double minY = f.pos().y;
            for (double t = 0; t < 2.0; t += DT) { f.pulso({}); minY = std::min(minY, f.pos().y); }
            CHECK_NEAR(1360 - minY, cartman ? 160.0 : 200.0, 8.0);
            CHECK(f.j->estaEnSuelo());                                     // vuelve a caer y aterriza
        }
    });
    seccion("Caída: al salirse del borde cae hasta el piso de abajo", [] {
        Fix f;
        f.ir(1150, 1010);                                                  // arriba de la torre del reflector
        CHECK(f.j->estaEnSuelo() && std::fabs(f.pos().y - 1010) < 1e-6);
        f.avanzar(3.0, teclas(1));
        CHECK_NEAR(f.pos().y, 1360, 1e-6);
        CHECK(f.pos().x > 1210);
    });
    seccion("Piso encerado: se desliza ≈ 7,5 veces más lejos (μ 0,08 vs 0,6)", [] {
        auto deslizar = [](double x, double y) {
            Fix f; f.ir(x, y);
            f.j->setVelocidad({150.0, 0.0});
            const double x0 = f.pos().x;
            for (double t = 0; t < 6.0 && std::fabs(f.j->getVelocidad().x) > 1.0; t += DT) f.pulso({});
            return f.pos().x - x0;
        };
        const double normal = deslizar(300, 1360), encerado = deslizar(1500, 1360);
        CHECK(normal > 5 && encerado > normal * 5.0);
        CHECK_NEAR(encerado / normal, 7.5, 1.5);
    });
    seccion("Escalera: entra, sube, baja y la suelta al llegar al piso", [] {
        Fix f;
        f.ir(3640, 1360);
        EntradaJugador e; e.arriba = true;
        f.avanzar(0.3, e);
        CHECK(f.j->estaEnEscalera());
        f.avanzar(2.0, e);
        CHECK(f.pos().y < 1150);
        EntradaJugador b; b.abajo = true;
        f.avanzar(6.0, b);
        CHECK(!f.j->estaEnEscalera());
        CHECK_NEAR(f.pos().y, 1360, 1.0);
    });
    seccion("Agacharse: baja la caja de colisión y se levanta al soltar", [] {
        Fix f;
        EntradaJugador e; e.abajo = true;
        f.avanzar(0.3, e);
        CHECK(f.j->estaAgachado() && f.j->getAlto() < f.j->getAltoNormal());
        f.avanzar(0.3);
        CHECK(!f.j->estaAgachado() && std::fabs(f.j->getAlto() - f.j->getAltoNormal()) < 1e-9);
    });
    seccion("Límites del mundo: no sale por la izquierda", [] {
        Fix f;
        f.avanzar(8.0, teclas(-1));
        CHECK(f.pos().x >= f.j->getAncho() / 2.0 - 1e-6);
    });
}

static void pruebasObjetivosYReglas() {
    seccion("Llave, puerta con llave y vitrina", [] {
        Fix f(false);                                                      // Butters
        f.ir(3772, 1360);
        EntradaJugador e; e.interactuar = true;
        f.pulso(e);
        CHECK(!f.n.puertaAbierta());                                       // sin llave no abre
        CHECK(f.n.getMapa().chocaSolido(f.n.cajaPuerta()) != nullptr);
        f.ir(4730, 584);                                                   // la llave de la mesa
        CHECK(f.j->cantidad(TipoItem::LLAVE) == 1);
        f.ir(3772, 1360);
        f.pulso(e);
        CHECK(f.n.puertaAbierta());
        CHECK(f.n.getMapa().chocaSolido(f.n.cajaPuerta()) == nullptr);     // ya se puede pasar
        CHECK(f.j->cantidad(TipoItem::LLAVE) == 0);
        f.ir(4430, 1360);
        int golpes = 0;
        while (!f.n.getVitrina()->estaRota() && golpes < 10) { f.pulso(e); f.avanzar(0.5); ++golpes; }
        CHECK(golpes == 3);                                                // Butters: 3 golpes
        f.avanzar(0.1, teclas(1));
        CHECK(f.n.tieneEspada() || (f.avanzar(0.8, teclas(1)), f.n.tieneEspada()));
    });
    seccion("Vitrina: Cartman 2 golpes; fortachón 1", [] {
        for (bool fortachon : {false, true}) {
            Fix f(true);
            f.ir(4430, 1360);
            if (fortachon) {
                Item papas(TipoItem::PASABOCAS, {0, 0});
                f.j->recoger(papas);
                EntradaJugador h; h.habilidad = true; f.pulso(h);
            }
            EntradaJugador e; e.interactuar = true;
            int golpes = 0;
            while (!f.n.getVitrina()->estaRota() && golpes < 10) { f.pulso(e); f.avanzar(0.5); ++golpes; }
            CHECK(golpes == (fortachon ? 1 : 2));
        }
    });
    seccion("Victoria: solo con la espada, y el puntaje sale de las reglas", [] {
        Fix f;
        f.ir(100, 1360);                                                   // en el portón SIN espada
        CHECK(f.n.estado() == EstadoNivel1::EN_CURSO);
        CHECK(!f.n.mensajes().empty());
        // con la espada
        Item espada(TipoItem::ESPADA, {100, 1360});
        f.j->recoger(espada);
        f.n.forzarFinParaPruebas(EstadoNivel1::EN_CURSO);
        // (la espada del inventario no basta: la bandera la pone el nivel al recogerla de la vitrina)
        f.ir(4430, 1360);
        f.ir(4730, 584); f.ir(3772, 1360);
        EntradaJugador e; e.interactuar = true; f.pulso(e);
        f.ir(4430, 1360);
        for (int g = 0; g < 4 && !f.n.getVitrina()->estaRota(); ++g) { f.pulso(e); f.avanzar(0.5); }
        f.avanzar(1.0, teclas(1));
        CHECK(f.n.tieneEspada());
        f.ir(100, 1360, 0.1);
        CHECK(f.n.estado() == EstadoNivel1::VICTORIA && f.n.esVictoria() && f.n.terminado());
        const DesglosePuntaje& p = f.n.puntaje();
        CHECK(p.base == Const::PUNTOS_BASE);
        CHECK(p.sinAlarma == Const::PUNTOS_SIN_ALARMA);
        CHECK(p.tiempo == static_cast<int>(f.n.getReloj().tiempoRestante()) * Const::PUNTOS_POR_SEGUNDO);
        CHECK(p.total == p.base + p.tiempo + p.sinAlarma + p.papas + p.bonusPapas);
        CHECK(f.n.estaCompletado());
    });
    seccion("Derrota por tiempo: 4:00 se acaban sin la espada", [] {
        Fix f;
        for (int i = 0; i < 241 * 60; ++i) f.n.actualizar(1.0 / 60.0, {});
        CHECK(f.n.estado() == EstadoNivel1::DERROTA_TIEMPO);
        CHECK(!f.n.razonDerrota().empty());
        const Vector2D p0 = f.pos();
        f.avanzar(1.0, teclas(1));
        CHECK_NEAR(f.pos().x, p0.x, 1e-9);                                 // el juego terminó: ya no se mueve nada
    });
    seccion("Tres capturas = derrota; cada una resta 20 s", [] {
        Fix f;
        const double t0 = f.n.getReloj().tiempoRestante();
        CHECK(!f.n.registrarCaptura());
        CHECK_NEAR(f.n.getReloj().tiempoRestante(), t0 - 20.0, 1e-9);
        CHECK(!f.n.registrarCaptura());
        CHECK(f.n.registrarCaptura());
        CHECK(f.n.getCapturas() == 3);
        CHECK_NEAR(f.n.getReloj().tiempoRestante(), t0 - 60.0, 1e-9);
    });
    seccion("Armario: esconderse y salir con E", [] {
        Fix f;
        f.ir(2100, 1360);
        EntradaJugador e; e.interactuar = true;
        f.pulso(e);
        CHECK(f.j->estaEscondido() && f.n.esconditeActual() != nullptr);
        f.pulso(e);
        CHECK(!f.j->estaEscondido());
    });
    seccion("Piedra: se recoge, se lanza en parábola y hace ruido", [] {
        Fix f;
        f.ir(820, 1360);
        CHECK(f.j->cantidad(TipoItem::PIEDRA) == 1);
        EntradaJugador a; a.apuntando = true; a.mundoMouse = {1000, 1250};
        f.avanzar(0.6, a);
        CHECK(f.n.estaApuntando() && !f.n.trayectoria().empty());
        CHECK(f.n.cargaLanzamiento() > 0.4);
        EntradaJugador l; l.lanzar = true; l.mundoMouse = {1000, 1250};
        f.pulso(l);
        CHECK(f.j->cantidad(TipoItem::PIEDRA) == 0);
        CHECK(f.n.getProyectiles().size() == 1);
        bool hubo = false;
        for (double t = 0; t < 3.0; t += DT) { f.pulso({}); hubo = hubo || !f.n.ondas().empty(); }
        CHECK(hubo);                                                       // el golpe contra el suelo suena
    });
    seccion("Pista del walkie-talkie cambia con el avance", [] {
        Fix f;
        const std::string p0 = f.n.pista();
        f.ir(4730, 584);
        const std::string p1 = f.n.pista();
        CHECK(p0 != p1 && p0.find("Butters") != std::string::npos);
        Fix g(false);
        CHECK(g.n.pista().find("Cartman") != std::string::npos);
    });
}

static void pruebasGuardias() {
    seccion("Guardias: 4 rondas del JSON; ninguno nace sobre el jugador", [] {
        Fix f(true, true);
        CHECK(f.n.guardias().size() == 4);
        for (const Policia* g : f.n.guardias()) CHECK(g->getPosicion().distancia(f.pos()) > 200.0);
    });
    seccion("Patrulla: el guardia de la biblioteca recorre su ronda de ida y vuelta", [] {
        Fix f(true, true);
        f.ir(3000, 1360, 0.0);                                             // el jugador, abajo y lejos de todas las rondas
        Policia* g = f.n.guardias()[1];
        double minX = 1e9, maxX = -1e9;
        for (double t = 0; t < 40.0; t += 0.05) { f.avanzar(0.05); minX = std::min(minX, g->getPosicion().x); maxX = std::max(maxX, g->getPosicion().x); }
        CHECK(minX >= 2655 && minX < 2700);
        CHECK(maxX > 3500 && maxX <= 3565);
        CHECK(g->getAgente()->estado == EstadoAgente::PATRULLAR && f.n.getCapturas() == 0);
        for (const Policia* otro : f.n.guardias()) CHECK(otro->getPosicion().y > 600);   // todos siguen en su piso
    });
    seccion("Visión: ve de frente dentro del alcance (160 px) y no más lejos", [] {
        Fix f(true, true);                                                 // guardia del jardín: mira a la izquierda desde x = 1080
        f.ir(940, 1360, 0.0);                                              // 140 px delante, quieto
        f.avanzar(0.6);
        CHECK(f.n.jugadorVisto() || f.n.getCapturas() > 0 || f.n.guardias()[0]->getAgente()->estado == EstadoAgente::PERSEGUIR);
        Fix g(true, true);
        g.ir(800, 1360, 0.0);                                              // 280 px: fuera del alcance
        g.avanzar(0.4);
        CHECK(g.n.guardias()[0]->getAgente()->estado == EstadoAgente::PATRULLAR);
        CHECK(!g.n.jugadorVisto());
    });
    seccion("Visión: por la espalda no ve (y el cono no atraviesa pisos)", [] {
        Fix f(true, true);                                                 // guardia del corredor: x = 1420 caminando a la derecha
        f.ir(1330, 1360, 0.0);                                             // 90 px detrás de él, sin hacer ruido
        f.avanzar(0.5);
        CHECK(f.n.guardias()[2]->getAgente()->estado == EstadoAgente::PATRULLAR && !f.n.jugadorVisto());
        Fix g(true, true);                                                 // en el comedor, justo debajo del guardia de la biblioteca
        g.ir(2800, 1360, 0.0);
        g.avanzar(4.0);
        CHECK(g.n.guardias()[1]->getAgente()->estado == EstadoAgente::PATRULLAR);
        CHECK(g.n.getCapturas() == 0);
    });
    seccion("Visión: en cuartos oscuros alcanza la mitad; con luz, el doble", [] {
        MapaCuadricula m; m.cargar(jsonNivel());
        ModuloPercepcion pc; pc.mapa = &m;
        ContextoAgente ctx;
        CHECK_NEAR(pc.alcanceVisionEn({500, 1300}, ctx), 160.0, 1e-9);
        CHECK_NEAR(pc.alcanceVisionEn({3000, 500}, ctx), 80.0, 1e-9);
        ctx.iluminado = [](const Vector2D&) { return true; };
        CHECK_NEAR(pc.alcanceVisionEn({500, 1300}, ctx), 320.0, 1e-9);
    });
    seccion("Oído: una piedra cerca hace que el guardia vaya a investigar", [] {
        Fix f(true, true);
        f.ir(2000, 640, 0.0);                                              // el jugador, lejos (azotea)
        Policia* g = f.n.guardias()[0];
        f.avanzar(0.2);
        EventoRuido e; e.origen = {g->getPosicion().x - 120.0, 1360.0}; e.tipo = TipoRuido::OBJETO_LANZADO; e.intensidad = 0.9;
        f.n.getBus().publicar(e);
        f.pulso({});
        CHECK(g->getAgente()->estado == EstadoAgente::INVESTIGAR || g->getAgente()->razonamiento.sospecha >= 30.0);
    });
    seccion("Captura: ≤ 20 px, +1 captura, −20 s, vuelve al punto seguro y los guardias se reinician", [] {
        Fix f(true, true);
        const double t0 = f.n.getReloj().tiempoRestante();
        f.ir(900, 1360, 0.0);
        double t = 0;
        while (f.n.getCapturas() == 0 && t < 6.0) { f.avanzar(1.0 / 60); t += 1.0 / 60; }
        CHECK(f.n.getCapturas() == 1);
        CHECK(f.n.getReloj().tiempoRestante() < t0 - 19.0);
        CHECK(f.n.jugadorInvulnerable());
        CHECK_NEAR(f.pos().x, 260, 1.0);                                   // checkpoint = aparición
        CHECK_NEAR(f.n.guardias()[0]->getPosicion().x, 1080, 6.0);         // el guardia vuelve a su punto de ronda
        CHECK(f.n.guardias()[0]->getAgente()->estado == EstadoAgente::PATRULLAR);
        CHECK_NEAR(f.mem.pDistraccion, 0.2, 1e-9);
        CHECK(!f.mem.mapaCalor.empty());                                   // la MEMORIA no se borra: sabe dónde lo vieron
        CHECK(f.n.estado() == EstadoNivel1::EN_CURSO);
    });
    seccion("Escondido en el armario: el guardia pasa de largo", [] {
        Fix f(true, true);
        f.ir(2100, 1360, 0.0);
        EntradaJugador e; e.interactuar = true; f.pulso(e);
        f.avanzar(25.0);
        CHECK(f.j->estaEscondido() && f.n.getCapturas() == 0 && !f.n.alarmaActiva());
    });
    seccion("Alarma: dura 30 s; si nadie te ve, no hay escalada", [] {
        Fix f(true, true);
        f.ir(2100, 1360, 0.0);
        EntradaJugador e; e.interactuar = true; f.pulso(e);                // se esconde
        f.n.forzarAlarma({2100, 1360});
        CHECK(f.n.alarmaActiva() && f.n.alarmaRestante() > 29.0);
        f.avanzar(29.0);
        CHECK(f.n.alarmaActiva());
        f.avanzar(2.0);
        CHECK(!f.n.alarmaActiva());
        CHECK(f.n.getNivelAlerta() == 0 && f.n.guardias().size() == 4 && f.n.alarmasDisparadas() == 1);
    });
    seccion("Alarma: si te ven durante ella, sube el nivel de alerta y llega un guardia más", [] {
        Fix f;                                                              // guardias quietos; el reflector sí funciona
        f.ir(1150, 1010, 0.0);                                              // encima de la torre, a la vista del reflector
        double t = 0;
        while (!f.n.alarmaActiva() && t < 30.0) { f.avanzar(0.1); t += 0.1; }
        CHECK(f.n.alarmaActiva());                                          // el reflector lo descubrió y disparó la alarma
        t = 0;
        while (f.n.alarmaActiva() && t < 40.0) { f.avanzar(0.1); t += 0.1; }
        CHECK(!f.n.alarmaActiva());
        CHECK(f.n.getNivelAlerta() >= 1 && f.n.guardias().size() >= 5);
    });
    seccion("Aprendizaje: tras 3 trampas con piedras, P > 0,6 y deja de caer", [] {
        MemoriaAgente mem;
        ModuloAprendizaje ap; ap.memoria = &mem;
        Interaccion trampa;
        trampa.estimulo.tipo = TipoEstimulo::AUDITIVO; trampa.estimulo.ruido = TipoRuido::OBJETO_LANZADO;
        trampa.resultado = ResultadoAccion{true, false, 3.0};              // fue a mirar y no había nadie
        ap.aprender(trampa, nullptr, true);
        CHECK_NEAR(mem.pDistraccion, 0.4, 1e-9);
        ap.aprender(trampa, nullptr, true);
        CHECK_NEAR(mem.pDistraccion, 0.55, 1e-9);
        CHECK(mem.pDistraccion < 0.6);
        ap.aprender(trampa, nullptr, true);
        CHECK(mem.pDistraccion > 0.6);                                      // supera el umbral de desconfianza
        Interaccion real = trampa; real.resultado.jugadorEncontrado = true;
        ap.aprender(real, nullptr, true);
        CHECK(mem.pDistraccion < 0.6 * 1.0 + 1e-9 && mem.pDistraccion > 0.4);   // encontrar al intruso la baja
        for (int i = 0; i < 80; ++i) ap.aprender(trampa, nullptr, false);
        CHECK(static_cast<int>(mem.historial.size()) == MemoriaAgente::MAX_HISTORIAL);   // solo se guardan las últimas 50
    });
    seccion("Aprendizaje: el mapa de calor se llena donde lo ven y se enfría con el tiempo", [] {
        Fix f(true, true);
        f.ir(900, 1360, 0.0);
        f.avanzar(1.0);
        CHECK(!f.mem.mapaCalor.empty());
        double suma0 = 0; for (auto& kv : f.mem.mapaCalor) suma0 += kv.second;
        f.ir(2000, 640, 0.0);
        f.avanzar(20.0);
        double suma1 = 0; for (auto& kv : f.mem.mapaCalor) suma1 += kv.second;
        CHECK(suma1 < suma0);
    });
}

// ---------------------------------------------------------------------------------------------------
static void pruebasDibujo() {
    Recursos rec; std::string err;
    CHECK(rec.cargar(g_assets, &err));
    if (!err.empty()) std::cout << "  recursos: " << err << "\n";
    seccion("Recursos: imágenes y hojas de sprites", [&] {
        CHECK(!rec.rutaImagen("fondo1").empty() && !rec.rutaImagen("llave").empty());
        CHECK(rec.rutaImagen("no_existe").empty());
        const HojaSprites* h = rec.hoja("cartman");
        CHECK(h && h->anchoCuadro == 128 && h->tiene("idle") && h->tiene("jump") && h->tiene("climb"));
        CHECK(rec.hoja("policia") && rec.hoja("policia")->tiene("ataque"));
        CHECK(rec.hoja("cartman_dictador") && rec.hoja("butters") && rec.hoja("llave") == nullptr);
    });
    seccion("Animador: el cuadro cicla y respeta el bucle", [&] {
        const HojaSprites& h = *rec.hoja("cartman");
        const Animacion& w = h.anims.at("walk");
        CHECK(celdaDe(h, "walk", 0.0).frame == 0);
        CHECK(celdaDe(h, "walk", 1.0 / w.fps + 0.001).frame == 1);
        CHECK(celdaDe(h, "walk", w.frames / w.fps + 0.001).frame == 0);                // vuelve al inicio
        CHECK(celdaDe(h, "walk", 100.0, false).frame == w.frames - 1);                  // sin bucle: se queda en el último
        CHECK(celdaDe(h, "inexistente", 0.0).frame == 0);                               // si falta la animación, usa idle
    });
    seccion("Escena del Nivel 1: fondo, personaje, guardia y HUD", [&] {
        Fix f(true, true);
        f.avanzar(0.3);
        OpcionesVista op;
        Escena e;
        dibujarNivel1(e, f.n, rec, op);
        auto cuenta = [&](TipoCmd t, const std::string& clave = "") { int n = 0; for (const Cmd& c : e.cmds) if (c.tipo == t && (clave.empty() || c.clave == clave)) ++n; return n; };
        CHECK(cuenta(TipoCmd::SPRITE, "fondo1") == 1);
        CHECK(cuenta(TipoCmd::SPRITE, "cartman") == 1);
        CHECK(cuenta(TipoCmd::SPRITE, "policia") >= 1);
        CHECK(cuenta(TipoCmd::SPRITE, "reflector") == 1);                              // el jardín tiene el reflector
        bool reloj = false, sala = false;
        for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::TEXTO) { if (c.texto == "03:59" || c.texto == "04:00") reloj = true; if (c.texto == "Jardín y portón") sala = true; }
        CHECK(reloj && sala);
        for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::SPRITE) CHECK(!rec.rutaImagen(c.clave).empty());   // toda imagen pedida existe
        std::string err2; Json j = Json::parsear(e.aJson(), &err2);
        CHECK(err2.empty() && j["cmds"].tam() == e.cmds.size());
        op.clavePersonaje = "butters";
        dibujarNivel1(e, f.n, rec, op);
        CHECK(cuenta(TipoCmd::SPRITE, "butters") == 1 && cuenta(TipoCmd::SPRITE, "cartman") == 0);
    });
    seccion("Escena: alarma, escondite, cono de visión y objetos aparecen/desaparecen", [&] {
        Fix f(true, true);
        OpcionesVista op; Escena e;
        auto tiene = [&](TipoCmd t, const std::string& txt) { for (const Cmd& c : e.cmds) if (c.tipo == t && c.texto.find(txt) != std::string::npos) return true; return false; };
        f.avanzar(0.1);
        dibujarNivel1(e, f.n, rec, op);
        CHECK(!tiene(TipoCmd::TEXTO, "ALARMA"));
        f.n.forzarAlarma({260, 1360});
        dibujarNivel1(e, f.n, rec, op);
        CHECK(tiene(TipoCmd::TEXTO, "ALARMA"));
        int conos = 0; for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::POLIGONO) ++conos;
        CHECK(conos >= 1);
        op.mostrarConos = false;
        dibujarNivel1(e, f.n, rec, op);
        int sinConos = 0; for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::POLIGONO) ++sinConos;
        CHECK(sinConos == 0);
        // recoger la llave la quita del mundo y la pone en el inventario del HUD
        Fix g;
        g.ir(4730, 584, 0.2);
        Escena e2;
        dibujarNivel1(e2, g.n, rec, op);
        int llaves = 0; for (const Cmd& c : e2.cmds) if (c.tipo == TipoCmd::SPRITE && c.clave == "llave") ++llaves;
        CHECK(llaves == 1);                                                              // solo en el HUD
        Fix h;
        h.ir(4300, 584, 0.2);                                                            // misma sala, sin recogerla
        dibujarNivel1(e2, h.n, rec, op);
        llaves = 0; for (const Cmd& c : e2.cmds) if (c.tipo == TipoCmd::SPRITE && c.clave == "llave") ++llaves;
        CHECK(llaves == 1);                                                              // en el mundo (y no en el HUD)
    });
}

// ---------------------------------------------------------------------------------------------------
static void pulsar(Aplicacion& a, Tecla t) { a.teclaPresionada(t); a.teclaSoltada(t); }
static void correr(Aplicacion& a, double s) { for (double t = 0; t < s; t += 1.0 / 60) a.actualizar(1.0 / 60); }

static void pruebasAplicacion() {
    const std::string archivo = "pruebas_progreso.tmp";
    std::remove(archivo.c_str());
    const ModoEasterEgg modoAntes = ProgresoSecreto::modo();
    ProgresoSecreto::setModo(ModoEasterEgg::TEMPORAL_SOLO_NIVEL1);

    seccion("Aplicación: menú → controles → selección → partida → pausa → menú", [&] {
        Aplicacion app(g_assets, archivo);
        std::string err;
        CHECK(app.iniciar(&err));
        CHECK(app.estado() == EstadoJuego::MENU);
        pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ACEPTAR);
        CHECK(app.mostrandoControles());
        pulsar(app, Tecla::ACEPTAR);
        CHECK(!app.mostrandoControles() && app.estado() == EstadoJuego::MENU);
        pulsar(app, Tecla::ACEPTAR);
        CHECK(app.estado() == EstadoJuego::SELECCION);
        pulsar(app, Tecla::DERECHA); pulsar(app, Tecla::ACEPTAR);
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.personajeElegido() == TipoPersonaje::BUTTERS && app.nivel() != nullptr);
        const double x0 = app.nivel()->getJugador()->getPosicion().x;
        app.teclaPresionada(Tecla::DERECHA); correr(app, 1.0); app.teclaSoltada(Tecla::DERECHA);
        CHECK(app.nivel()->getJugador()->getPosicion().x > x0 + 60);
        pulsar(app, Tecla::PAUSA);
        CHECK(app.estado() == EstadoJuego::PAUSA);
        const double xp = app.nivel()->getJugador()->getPosicion().x;
        correr(app, 1.0);
        CHECK_NEAR(app.nivel()->getJugador()->getPosicion().x, xp, 1e-9);               // en pausa nada se mueve
        pulsar(app, Tecla::PAUSA);
        CHECK(app.estado() == EstadoJuego::JUGANDO);
        app.perdioFoco();
        CHECK(app.estado() == EstadoJuego::PAUSA);                                       // pausa automática al perder el foco
        pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ACEPTAR);
        CHECK(app.estado() == EstadoJuego::MENU && app.nivel() == nullptr);
    });
    seccion("Aplicación: salto con buffer, interacción y puntería con el mouse", [&] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);                         // Jugar → Cartman
        CHECK(app.estado() == EstadoJuego::JUGANDO);
        app.teclaPresionada(Tecla::SALTO); correr(app, 0.2);
        CHECK(app.nivel()->getJugador()->getPosicion().y < 1360 - 20);                   // saltó
        correr(app, 2.0);
        CHECK(app.nivel()->getJugador()->estaEnSuelo());
        app.nivel()->teletransportarJugador({820, 1360});
        correr(app, 0.2);
        CHECK(app.nivel()->getJugador()->cantidad(TipoItem::PIEDRA) == 1);
        app.mouseMovido(900, 300); app.mouseBoton(true, 900, 300); correr(app, 0.5);
        CHECK(app.nivel()->estaApuntando());
        app.mouseBoton(false, 900, 300); correr(app, 0.1);
        CHECK(app.nivel()->getJugador()->cantidad(TipoItem::PIEDRA) == 0);
    });
    seccion("Aplicación: botones con el mouse", [&] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        app.mouseMovido(640, 480); app.mouseBoton(true, 640, 480);                        // «Cómo se juega»
        CHECK(app.mostrandoControles());
        app.mouseBoton(true, 640, 670);                                                    // «Volver»
        CHECK(!app.mostrandoControles());
        app.mouseBoton(true, 640, 410);                                                    // «Jugar»
        CHECK(app.estado() == EstadoJuego::SELECCION);
        app.mouseBoton(true, 880, 300);                                                    // tarjeta de Butters
        app.mouseBoton(true, 640, 650);                                                    // «Jugar con Butters»
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.personajeElegido() == TipoPersonaje::BUTTERS);
    });
    seccion("Easter egg TEMPORAL: completar solo el Nivel 1 desbloquea el atuendo; es secreto hasta entonces", [&] {
        Aplicacion app(g_assets, archivo);
        app.iniciar();
        CHECK(!app.gestor().getProgreso().dictadorDesbloqueado());
        Escena e;
        pulsar(app, Tecla::ACEPTAR);                                                       // selección
        app.dibujar(e);
        for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::TEXTO) CHECK(c.texto.find("atuendo") == std::string::npos);   // no se menciona
        pulsar(app, Tecla::IZQUIERDA); pulsar(app, Tecla::SKIN);
        CHECK(app.claveSprite() == "cartman");                                             // T no hace nada si está bloqueado
        pulsar(app, Tecla::ACEPTAR);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::DERROTA_TIEMPO);
        correr(app, 3.0);
        CHECK(app.estado() == EstadoJuego::DERROTA && !app.gestor().getProgreso().dictadorDesbloqueado());   // perder no desbloquea
        pulsar(app, Tecla::ACEPTAR);                                                       // Reintentar
        CHECK(app.estado() == EstadoJuego::JUGANDO);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA);
        correr(app, 3.0);
        CHECK(app.estado() == EstadoJuego::VICTORIA && app.gestor().getProgreso().dictadorDesbloqueado() && app.avisoDesbloqueoVisible());
        pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ACEPTAR);                           // menú
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::IZQUIERDA);
        pulsar(app, Tecla::SKIN);
        CHECK(app.claveSprite() == "cartman_dictador");
        pulsar(app, Tecla::ACEPTAR);
        CHECK(app.nivel()->getJugador() != nullptr);
        Cartman* c = dynamic_cast<Cartman*>(app.nivel()->getJugador());
        CHECK(c && c->claveSprite() == "cartman_dictador");
        pulsar(app, Tecla::PAUSA); pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ACEPTAR);
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::DERECHA); pulsar(app, Tecla::SKIN);   // la tecla T no sirve sobre Butters
        pulsar(app, Tecla::ACEPTAR);
        CHECK(app.personajeElegido() == TipoPersonaje::BUTTERS && app.claveSprite() == "butters");   // Butters no usa el atuendo de Cartman
        CHECK(dynamic_cast<Butters*>(app.nivel()->getJugador()) != nullptr);
    });
    seccion("Easter egg: el desbloqueo se guarda en disco y no se arrastra al cambiar la regla", [&] {
        {   std::ifstream f(archivo); std::stringstream ss; ss << f.rdbuf();
            CHECK(ss.str().find("dictador=1") != std::string::npos && ss.str().find("modo=T") != std::string::npos); }
        Aplicacion app2(g_assets, archivo);
        app2.iniciar();
        CHECK(app2.gestor().getProgreso().dictadorDesbloqueado());                         // se conserva entre ejecuciones
        ProgresoSecreto::setModo(ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO);                  // se endurece la regla…
        Aplicacion app3(g_assets, archivo);
        app3.iniciar();
        CHECK(!app3.gestor().getProgreso().dictadorDesbloqueado());                        // …y el desbloqueo «fácil» ya no vale
        ProgresoSecreto::setModo(ModoEasterEgg::TEMPORAL_SOLO_NIVEL1);
    });
    seccion("Easter egg ORIGINAL: terminar solo el Nivel 1 NO lo desbloquea (hace falta también el Nivel 2)", [&] {
        ProgresoSecreto::setModo(ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO);
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA);
        correr(app, 3.0);
        CHECK(app.estado() == EstadoJuego::VICTORIA);
        CHECK(!app.gestor().getProgreso().dictadorDesbloqueado() && !app.avisoDesbloqueoVisible());
        CHECK(app.gestor().getProgreso().resultadoActual(1).esRecord);                      // el Nivel 1 sí fue récord (≈1 s ≤ 120 s)…
        app.gestor().terminarNivel(2, true, 90.0);                                          // …pero el Nivel 2 fuera de récord
        CHECK(!app.gestor().getProgreso().dictadorDesbloqueado());
        app.gestor().terminarNivel(2, true, 50.0);                                          // Nivel 2 en récord (≤ 60 s) → ahora sí
        CHECK(app.gestor().getProgreso().dictadorDesbloqueado());
        ProgresoSecreto::setModo(ModoEasterEgg::TEMPORAL_SOLO_NIVEL1);
    });
    seccion("Reintentar: los guardias conservan lo aprendido", [&] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.gestor().getMemoriaGuardias().pDistraccion = 0.77;
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::DERROTA_CAPTURAS);
        correr(app, 3.0);
        CHECK(app.estado() == EstadoJuego::DERROTA);
        pulsar(app, Tecla::ACEPTAR);
        CHECK(app.estado() == EstadoJuego::JUGANDO);
        CHECK_NEAR(app.gestor().getMemoriaGuardias().pDistraccion, 0.77, 1e-12);
        CHECK(app.nivel()->getCapturas() == 0 && app.nivel()->estado() == EstadoNivel1::EN_CURSO);   // nivel nuevo
    });
    seccion("Todas las pantallas se dibujan sin pedir imágenes inexistentes", [&] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        Escena e;
        std::set<std::string> claves;
        auto revisar = [&] { app.dibujar(e); CHECK(!e.cmds.empty()); for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::SPRITE) claves.insert(c.clave); };
        revisar();                                                                          // menú
        pulsar(app, Tecla::ABAJO); pulsar(app, Tecla::ACEPTAR); revisar(); pulsar(app, Tecla::ACEPTAR);   // controles
        pulsar(app, Tecla::ACEPTAR); revisar();                                              // selección
        pulsar(app, Tecla::ACEPTAR); correr(app, 0.5); revisar();                           // partida
        pulsar(app, Tecla::PAUSA); revisar();                                                // pausa
        pulsar(app, Tecla::PAUSA);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA); correr(app, 3.0); revisar();           // victoria del Nivel 1
        pulsar(app, Tecla::ACEPTAR);                                                         // «Ir al Nivel 2»
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.nivel2() != nullptr && app.nivel() == nullptr);
        correr(app, 0.5); revisar();                                                         // huida
        pulsar(app, Tecla::PAUSA); revisar(); pulsar(app, Tecla::PAUSA);                     // pausa en el Nivel 2
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::DERROTA_FRENTE); correr(app, 3.0); revisar();   // derrota del Nivel 2
        pulsar(app, Tecla::ACEPTAR);                                                         // «Reintentar»: vuelve a la huida
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.nivel2() != nullptr);
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::VICTORIA); correr(app, 3.0); revisar();          // pantalla final
        CHECK(app.estado() == EstadoJuego::VICTORIA && app.numeroNivel() == 2);
        pulsar(app, Tecla::ACEPTAR);                                                         // «Jugar de nuevo» → Nivel 1
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.nivel() != nullptr);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::DERROTA_CAPTURAS); correr(app, 3.0); revisar();   // derrota del Nivel 1
        for (const std::string& k : claves) CHECK(!app.recursos().rutaImagen(k).empty());
    });
    ProgresoSecreto::setModo(modoAntes);
    std::remove(archivo.c_str());
}

int main(int argc, char** argv) {
    if (argc > 1) g_assets = argv[1];
    std::cout << "Pruebas del Nivel 1 jugable (assets: " << g_assets << ")\n";
    std::cout << "[Json]\n";                    pruebasJson();
    std::cout << "[Mapa]\n";                    pruebasMapa();
    std::cout << "[Físicas del jugador]\n";     pruebasFisicaJugador();
    std::cout << "[Objetivos y reglas]\n";      pruebasObjetivosYReglas();
    std::cout << "[Guardias y agente]\n";       pruebasGuardias();
    std::cout << "[Dibujo]\n";                  pruebasDibujo();
    std::cout << "[Aplicación]\n";              pruebasAplicacion();
    std::cout << "\n" << g_checks << " verificaciones, " << g_fallos << " fallos\n";
    return g_fallos == 0 ? 0 : 1;
}
