// Pruebas de la capa lógica (sin framework externo). Salida: 0 si todo pasa, 1 si algo falla.
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

#include "agente/AgenteInteligente.h"
#include "entorno/Candelabro.h"
#include "entorno/Escondite.h"
#include "entorno/Item.h"
#include "entorno/PisoEncerado.h"
#include "entorno/ProyectilParabolico.h"
#include "entorno/Reflector.h"
#include "entorno/Toldo.h"
#include "entorno/Vitrina.h"
#include "fisica/CaidaConArrastre.h"
#include "fisica/FriccionCinetica.h"
#include "fisica/MasaResorte.h"
#include "fisica/MovimientoCircular.h"
#include "fisica/MovimientoParabolico.h"
#include "fisica/PenduloAmortiguado.h"
#include "niveles/Camara.h"
#include "niveles/GestorJuego.h"
#include "niveles/Mapa.h"
#include "niveles/Nivel.h"
#include "nucleo/BusEventos.h"
#include "nucleo/ProgresoSecreto.h"
#include "nucleo/Temporizador.h"
#include "personajes/Butters.h"
#include "personajes/Cartman.h"
#include "personajes/Comandante.h"
#include "personajes/Policia.h"
#include "personajes/Soldado.h"
#include "rasgos/Rasgos.h"

static int g_fallos = 0, g_checks = 0;
static std::string g_seccion;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++g_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++g_fallos;                                                                   \
            std::cout << "  FALLA [" << g_seccion << "] línea " << __LINE__ << ": " #cond "\n"; \
        }                                                                                 \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                             \
    do {                                                                                  \
        ++g_checks;                                                                       \
        const double _a = (a), _b = (b);                                                  \
        if (!(std::fabs(_a - _b) <= (tol))) {                                             \
            ++g_fallos;                                                                   \
            std::cout << "  FALLA [" << g_seccion << "] línea " << __LINE__ << ": " #a " = " << _a \
                      << " esperado " << _b << " (±" << (tol) << ")\n";                   \
        }                                                                                 \
    } while (0)

static void seccion(const std::string& nombre, const std::function<void()>& f) {
    g_seccion = nombre;
    const int antes = g_fallos;
    f();
    std::cout << (g_fallos == antes ? "  ok   " : "  FALLO ") << nombre << "\n";
}

static const double DT = 1.0 / 240.0;
static const double PI = 3.14159265358979323846;

// ------------------------------------------------------------------------------------------
static void pruebasNucleo() {
    seccion("Vector2D / Rectangulo / Temporizador", [] {
        Vector2D a(3, 4);
        CHECK_NEAR(a.magnitud(), 5.0, 1e-12);
        CHECK_NEAR(a.normalizado().magnitud(), 1.0, 1e-12);
        CHECK_NEAR((a + Vector2D(1, 1)).x, 4.0, 1e-12);
        CHECK_NEAR(Vector2D(0, 0).normalizado().magnitud(), 0.0, 1e-12);
        Rectangulo r(0, 0, 10, 10);
        CHECK(r.intersecta(Rectangulo(5, 5, 10, 10)));
        CHECK(!r.intersecta(Rectangulo(10, 0, 5, 5)));
        Temporizador t(5.0);
        t.actualizar(2.0);
        CHECK_NEAR(t.tiempoRestante(), 3.0, 1e-12);
        t.penalizar(20.0);
        CHECK(t.haExpirado());
    });

    seccion("BusEventos filtra por distancia y descarta ruido 0", [] {
        BusEventos bus;
        EventoRuido a; a.origen = {0, 0}; a.intensidad = 1.0; a.tipo = TipoRuido::GRITO;
        EventoRuido b; b.origen = {500, 0}; b.intensidad = 1.0;
        EventoRuido c; c.origen = {10, 0}; c.intensidad = 0.0;
        bus.publicar(a); bus.publicar(b); bus.publicar(c);
        CHECK(bus.tamano() == 2);
        CHECK(bus.consumirCerca({0, 0}, 100).size() == 1);
        CHECK(bus.consumirCerca({0, 0}, 100).size() == 1);      // no se consume: otro guardia también lo oye
        CHECK_NEAR(a.alcance(), 260.0, 1e-9);                   // grito: 260 px (tabla del agente)
        bus.limpiar();
        CHECK(bus.tamano() == 0);
    });

    seccion("Camara: sala fija y scroll", [] {
        Camara cam(ModoVista::SALA_FIJA);
        CHECK_NEAR(cam.getPosicion().y, 720.0, 1e-9);           // empieza en el jardín (fila 1, col 0)
        Cartman c({1500, 1360});
        cam.seguir(c);
        CHECK(cam.getSalaActual() == std::make_pair(1, 1));
        CHECK_NEAR(cam.getPosicion().x, 1280.0, 1e-9);
        c.setPosicion({1500, 600});                              // azotea
        cam.seguir(c);
        CHECK(cam.getSalaActual() == std::make_pair(0, 1));

        Camara sc(ModoVista::SCROLL_HORIZONTAL, Rectangulo(0, 0, 6400, 720));
        c.setPosicion({1000, 600});
        sc.seguir(c);
        const double x1 = sc.getPosicion().x;
        CHECK_NEAR(x1, 1000 - 1280 * 0.4, 1e-9);
        c.setPosicion({700, 600});                               // se devuelve
        sc.seguir(c);
        CHECK_NEAR(sc.getPosicion().x, x1, 1e-9);                // la cámara no retrocede
        c.setPosicion({9000, 600});
        sc.seguir(c);
        CHECK_NEAR(sc.getPosicion().x, 6400 - 1280, 1e-9);       // tope del mundo
    });

    seccion("MapaCuadricula y MemoriaAgente", [] {
        MapaCuadricula m;
        m.inicializar(36, 128);
        for (int c = 0; c < 32; ++c) m.setTipo(34, c, TipoTile::SOLIDO);   // suelo del jardín (y = 1360)
        m.setTipo(30, 10, TipoTile::ESCALERA);
        CHECK(m.esTransitable(33, 5));          // aire con piso debajo
        CHECK(!m.esTransitable(30, 5));         // aire sin piso
        CHECK(!m.esTransitable(34, 5));         // dentro del suelo
        CHECK(m.esTransitable(30, 10));         // escalera
        CHECK(m.aCelda({205, 1365}) == std::make_pair(34, 5));

        MemoriaAgente mem;
        for (int i = 0; i < 60; ++i) mem.agregarInteraccion(Interaccion{});
        CHECK((int)mem.historial.size() == 50);
        CHECK_NEAR(mem.pDistraccion, 0.2, 1e-12);
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasFisica() {
    seccion("Parabólico: alcance, rebote decreciente y reposo", [] {
        MovimientoParabolico mp(0.5, 0.0);
        EstadoFisico e;
        e.pos = {0, 0};
        e.vel = MovimientoParabolico::velocidadInicial(500.0, PI / 4, true);
        const double alcance = MovimientoParabolico::alcanceHorizontal(500.0, PI / 4);
        double xPrimerRebote = 0, altura1 = 0, altura2 = 0, minY = 0;
        int fase = 0;
        for (int i = 0; i < 240 * 20; ++i) {
            mp.paso(e, DT);
            minY = std::min(minY, e.pos.y);
            if (mp.rebotes() == 1 && fase == 0) { xPrimerRebote = e.pos.x; altura1 = -minY; minY = 0; fase = 1; }
            if (mp.rebotes() == 2 && fase == 1) { altura2 = -minY; fase = 2; }
        }
        CHECK_NEAR(xPrimerRebote, alcance, 3.0);
        CHECK(altura2 < altura1);                // cada rebote pierde fuerza
        CHECK_NEAR(altura2 / altura1, 0.25, 0.02);   // e = 0,5 → altura × e²
        CHECK(e.enSuelo);                         // termina quieto en el piso
        CHECK_NEAR(MovimientoParabolico::alturaMaxima(500, PI / 2), 500.0 * 500.0 / (2 * Const::G), 1e-9);
    });

    seccion("Parabólico: puntería inversa (fórmula del Comandante)", [] {
        const Vector2D origen(0, 540), destino(450, 600);
        for (double ang : {PI / 4, 65 * PI / 180}) {
            Vector2D v = MovimientoParabolico::velocidadParaImpacto(origen, destino, ang);
            CHECK(v.magnitud() > 0);
            MovimientoParabolico mp(0.0, destino.y);
            EstadoFisico e{origen, v, false};
            for (int i = 0; i < 240 * 10 && !e.enSuelo; ++i) mp.paso(e, DT);
            CHECK_NEAR(e.pos.x, destino.x, 3.0);
        }
        // Objetivo en un techo (más arriba) también se alcanza
        const Vector2D techo(300, 420);
        Vector2D v = MovimientoParabolico::velocidadParaImpacto(origen, techo, PI / 4);
        CHECK(v.magnitud() > 0);
        // Hacia la izquierda
        Vector2D vi = MovimientoParabolico::velocidadParaImpacto(origen, {-300, 600}, PI / 4);
        CHECK(vi.x < 0);
        // Inalcanzable: techo muy alto y muy cerca con ángulo bajo
        Vector2D no = MovimientoParabolico::velocidadParaImpacto({0, 600}, {50, 0}, 20 * PI / 180);
        CHECK_NEAR(no.magnitud(), 0.0, 1e-12);
    });

    seccion("Péndulo amortiguado (candelabro)", [] {
        const double L = 160, th0 = 8 * PI / 180, gamma = 0.25;
        PenduloAmortiguado p(L, th0, gamma);
        CHECK_NEAR(p.anguloEn(0), th0, 1e-12);
        CHECK_NEAR(p.omega0(), std::sqrt(Const::G / L), 1e-9);
        // la envolvente decae: |θ(t)| ≤ θ0·e^(−γt)
        for (double t = 0; t < 30; t += 0.37) CHECK(std::fabs(p.anguloEn(t)) <= th0 * std::exp(-gamma * t) + 1e-12);
        CHECK_NEAR(p.anguloEn(p.periodo()), th0 * std::exp(-gamma * p.periodo()), 1e-9);   // vuelve a la cresta
        CHECK_NEAR(p.posicionExtremo({0, 0}, 1e9).y, L, 1e-6);   // al final cuelga recto
        Vector2D ext0 = p.posicionExtremo({100, 40}, 0);
        CHECK_NEAR(ext0.distancia({100, 40}), L, 1e-9);           // el largo no cambia
        // un golpe lo mece más fuerte
        PenduloAmortiguado q(L, th0, gamma);
        EstadoFisico e;
        for (int i = 0; i < 240 * 6; ++i) q.paso(e, DT);
        const double antes = q.envolvente(q.tiempo());
        q.perturbar(0.2);
        CHECK(q.envolvente(q.tiempo()) > antes + 0.19);
        CHECK(q.estaQuieto(1e-3) == false);
        CHECK_NEAR(q.anguloActual(), antes + 0.2, 1e-9);
        // velocidad analítica = derivada numérica
        const double h = 1e-6, t0 = 0.8;
        CHECK_NEAR(p.velocidad(t0), (p.anguloEn(t0 + h) - p.anguloEn(t0 - h)) / (2 * h), 1e-5);
    });

    seccion("Movimiento circular: reflector y alarma", [] {
        MovimientoCircular m({0, 0}, 400, 0.6, 0.0, 6.0, 1.0);
        EstadoFisico e;
        for (int i = 0; i < 240 * 5; ++i) m.paso(e, DT);
        CHECK_NEAR(m.anguloActual(), m.anguloEn(5.0), 1e-6);         // φ = φ0 + ω·t
        CHECK_NEAR(m.anguloActual(), 0.6 * 5, 1e-6);

        MovimientoCircular a({0, 0}, 400, 0.6, 0.0, 6.0, 1.0);
        a.acelerar(0.4);
        for (int i = 0; i < 240 * 5; ++i) a.paso(e, DT);
        CHECK_NEAR(a.anguloActual(), 0.6 * 5 + 0.5 * 0.4 * 25, 1e-6);  // φ = φ0 + ω·t + ½·α·t²
        CHECK_NEAR(a.omegaActual(), 0.6 + 0.4 * 5, 1e-9);
        for (int i = 0; i < 240 * 30; ++i) a.paso(e, DT);              // alarma muy larga: tope de velocidad
        CHECK_NEAR(a.omegaActual(), 6.0, 1e-9);
        a.terminarAceleracion();
        for (int i = 0; i < 240 * 10; ++i) a.paso(e, DT);               // frena hasta la velocidad normal
        CHECK_NEAR(a.omegaActual(), 0.6, 1e-9);
        CHECK_NEAR(Vector2D(e.pos).magnitud(), 400.0, 1e-6);            // el extremo sigue en el círculo
    });

    seccion("Fricción cinética: encerado vs normal", [] {
        FriccionCinetica enc(Const::MU_ENCERADO), nor(Const::MU_NORMAL);
        const double v0 = 200;
        CHECK_NEAR(enc.distanciaFrenado(v0), v0 * v0 / (2 * 0.08 * Const::G), 1e-9);
        EstadoFisico a{{0, 0}, {v0, 0}, true}, b{{0, 0}, {v0, 0}, true};
        for (int i = 0; i < 240 * 10; ++i) { enc.paso(a, DT); nor.paso(b, DT); }
        CHECK_NEAR(a.pos.x, enc.distanciaFrenado(v0), 0.5);
        CHECK_NEAR(b.pos.x, nor.distanciaFrenado(v0), 0.5);
        CHECK_NEAR(a.pos.x / b.pos.x, Const::MU_NORMAL / Const::MU_ENCERADO, 0.05);  // 7,5 veces más lejos
        CHECK_NEAR(a.vel.x, 0.0, 1e-12);                          // se detiene y no cambia de signo
        EstadoFisico c{{0, 0}, {-100, 0}, true};
        enc.paso(c, 0.1);
        CHECK(c.vel.x > -100 && c.vel.x < 0);
    });

    seccion("Masa–resorte: toldo (más pesado = más hundimiento)", [] {
        auto simular = [](double masa) {
            MasaResorte r(326.0, 3.0, masa, 40.0);
            r.setSuperficieY(600);
            r.iniciarContacto(masa, 626.0);
            EstadoFisico e{{0, 600}, {0, 626}, true};
            for (int i = 0; i < 240 * 3 && r.enContacto(); ++i) r.paso(e, DT);
            return r;
        };
        MasaResorte cartman = simular(1.4), butters = simular(0.8);
        CHECK(!cartman.enContacto() && !butters.enContacto());
        CHECK(cartman.elongacionMaxima() > butters.elongacionMaxima());
        CHECK_NEAR(cartman.elongacionMaxima(), 626.0 * std::sqrt(1.4 / 326.0), 6.0);   // y_máx ≈ v·√(m/k)
        CHECK(cartman.velocidadSalida() < 0 && butters.velocidadSalida() < 0);        // sale hacia arriba
        CHECK(std::fabs(cartman.velocidadSalida()) < 626.0);                           // el toldo frena (b)
        MasaResorte r(326.0, 3.0, 1.4, 40.0);
        r.iniciarContacto(1.4, 300);
        CHECK_NEAR(r.fuerza(), -3.0 * 300, 1e-9);                                      // F = −k·y − b·v con y = 0
    });

    seccion("Caída con arrastre (paraguas): velocidad terminal", [] {
        CaidaConArrastre c(Const::COEF_PARAGUAS_B, 1.4), b(Const::COEF_PARAGUAS_B, 0.8);
        CHECK_NEAR(c.velocidadTerminal(), 1.4 * Const::G / 6.0, 1e-9);
        CHECK(b.velocidadTerminal() < c.velocidadTerminal());                          // Butters cae más lento
        EstadoFisico e{{0, 0}, {0, 0}, false};
        for (int i = 0; i < 240; ++i) c.paso(e, DT);                                   // 1 s
        CHECK_NEAR(e.vel.y, c.velocidadEn(1.0), 1e-6);                                  // v = vmáx(1 − e^(−bt/m))
        for (int i = 0; i < 240 * 5; ++i) c.paso(e, DT);
        CHECK_NEAR(e.vel.y, c.velocidadTerminal(), 0.01);
        EstadoFisico rapido{{0, 0}, {900, 0}, false};     // abriendo el paraguas ya cayendo rápido: frena
        rapido.vel = {0, 900};
        for (int i = 0; i < 240 * 3; ++i) c.paso(rapido, DT);
        CHECK_NEAR(rapido.vel.y, c.velocidadTerminal(), 0.5);
    });
}

// ------------------------------------------------------------------------------------------
static void avanzar(Jugador& j, double seg, const Vector2D& dir = {0, 0}) {
    for (int i = 0; i < (int)(seg / DT); ++i) { j.mover(dir, DT); j.actualizar(DT); }
}

static void pruebasPersonajes() {
    seccion("Atributos: Cartman pesado/ruidoso, Butters liviano/silencioso", [] {
        Cartman c({0, 0});
        Butters b({0, 0});
        CHECK_NEAR(c.getMasa(), 1.4, 1e-12);
        CHECK_NEAR(b.getMasa(), 0.8, 1e-12);
        CHECK(c.getVelocidadBase() < b.getVelocidadBase());          // Cartman arranca más despacio
        CHECK(c.alturaDeSalto() < b.alturaDeSalto());                // Cartman salta menos
        CHECK(c.getRuidoBase() > b.getRuidoBase());                  // Cartman hace más ruido
        CHECK_NEAR(b.getRuidoBase(), 0.6, 1e-12);                    // ruido ×0,6
        CHECK(c.getVida() == 3 && c.estaVivo());
        CHECK(c.buscarRasgo("Gloton") && c.buscarRasgo("Berrinchudo"));
        CHECK(b.buscarRasgo("Miedoso") && b.buscarRasgo("AlterEgo"));
        CHECK(c.getTipo() == TipoPersonaje::CARTMAN && b.getTipo() == TipoPersonaje::BUTTERS);
        CHECK(b.buscarRasgo("Miedoso")->estaActivo());              // el miedo es permanente
    });

    seccion("Salto: altura = v²/2g y llega a las ramas del Nivel 1 (140 px)", [] {
        for (int quien = 0; quien < 2; ++quien) {
            std::unique_ptr<Jugador> j = quien == 0 ? std::unique_ptr<Jugador>(new Cartman({0, 0}))
                                                    : std::unique_ptr<Jugador>(new Butters({0, 0}));
            j->setSueloY(0);
            j->saltar();
            double minY = 0;
            bool aterrizo = false;
            for (int i = 0; i < 240 * 4; ++i) {
                j->actualizar(DT);
                minY = std::min(minY, j->getPosicion().y);
                if (j->estaEnSuelo()) { aterrizo = true; break; }
            }
            CHECK(aterrizo);
            CHECK_NEAR(-minY, j->alturaDeSalto(), 1.5);
            CHECK(-minY > 150.0);                         // supera las ramas (a 140 px del piso)
            auto ruidos = j->vaciarRuidos();
            CHECK(!ruidos.empty() && ruidos[0].tipo == TipoRuido::CAIDA);   // aterrizar fuerte hace ruido
        }
        Cartman c({0, 0}); Butters b({0, 0});
        CHECK(b.alturaDeSalto() > c.alturaDeSalto());
        c.saltar(); c.saltar();                            // en el aire no hay doble salto
        CHECK(c.getVelocidad().y < 0);
    });

    seccion("Piso encerado: Cartman resbala 7,5 veces más lejos", [] {
        auto deslizamiento = [](double mu) {
            Cartman c({0, 0});
            c.setMuSuelo(mu);
            avanzar(c, 4.0, {1, 0});
            const double vel = c.getVelocidad().x;
            const double x0 = c.getPosicion().x;
            avanzar(c, 5.0, {0, 0});
            return std::make_pair(vel, c.getPosicion().x - x0);
        };
        auto normal = deslizamiento(Const::MU_NORMAL);
        auto encerado = deslizamiento(Const::MU_ENCERADO);
        CHECK_NEAR(normal.first, 150.0, 1e-6);
        CHECK_NEAR(encerado.first, 150.0, 1e-6);
        CHECK_NEAR(normal.second, 150.0 * 150.0 / (2 * 0.6 * Const::G), 2.0);
        CHECK_NEAR(encerado.second, 150.0 * 150.0 / (2 * 0.08 * Const::G), 3.0);
        CHECK(encerado.second > 5 * normal.second);

        // PisoEncerado cambia el μ del jugador según dónde esté parado
        PisoEncerado piso(Rectangulo(1400, 1360, 1040, 80));
        Cartman c({1500, 1360});
        CHECK(piso.aplicarA(c));
        CHECK_NEAR(c.getMuSuelo(), 0.08, 1e-12);
        c.setPosicion({300, 1360});
        CHECK(!piso.aplicarA(c));
        CHECK_NEAR(c.getMuSuelo(), 0.6, 1e-12);
    });

    seccion("Ruido: Cartman > Butters; correr ×2; agachado menos; quieto 0", [] {
        Cartman c({0, 0}); Butters b({0, 0});
        CHECK_NEAR(c.emitirRuido().intensidad, 0.0, 1e-12);          // quieto: no hace ruido
        c.mover({1, 0}, 1.0); b.mover({1, 0}, 1.0);
        const double rc = c.emitirRuido().intensidad, rb = b.emitirRuido().intensidad;
        CHECK_NEAR(rc, 1.3, 1e-9);
        CHECK_NEAR(rb, 0.6, 1e-9);
        CHECK_NEAR(c.emitirRuido().alcance(), 130.0, 1e-9);          // pasos: 100 px × 1,3
        c.correr(true); c.mover({1, 0}, 1.0);
        CHECK_NEAR(c.emitirRuido().intensidad, rc * Const::RUIDO_CORRER, 1e-9);
        c.correr(false); c.agacharse(true); c.mover({1, 0}, 1.0);
        CHECK(c.emitirRuido().intensidad < rc);
        CHECK_NEAR(c.getVelocidad().x, 150.0 * 0.5, 1e-9);           // agachado es más lento
        CHECK_NEAR(c.getCaja().alto, 88.0 * Const::FACTOR_ALTO_AGACHADO, 1e-9);
        c.agacharse(false);
        CHECK_NEAR(c.getCaja().alto, 88.0, 1e-9);
    });

    seccion("Cartman glotón: fortachón 10 s (fuerza×2, vel×0,7, ruido×1,5)", [] {
        Cartman c({0, 0});
        c.usarHabilidad();                                            // sin papas: no pasa nada
        CHECK(!c.estaFortachon());
        c.agregarItem(TipoItem::PASABOCAS);
        c.usarHabilidad();
        CHECK(c.estaFortachon());
        CHECK_NEAR(c.modificadores().fuerza, 2.0, 1e-12);
        CHECK_NEAR(c.modificadores().velocidad, 0.7, 1e-12);
        CHECK_NEAR(c.modificadores().ruido, 1.5, 1e-12);
        c.mover({1, 0}, 1.0);
        CHECK_NEAR(c.getVelocidad().x, 150 * 0.7, 1e-9);
        avanzar(c, 9.5);
        CHECK(c.estaFortachon());
        avanzar(c, 0.6);
        CHECK(!c.estaFortachon());                                    // pasaron 10 s
        CHECK_NEAR(c.modificadores().fuerza, 1.0, 1e-9);
        CHECK_NEAR(c.modificadores().velocidad, 1.0, 1e-9);
        CHECK_NEAR(c.modificadores().ruido, 1.0, 1e-9);
        // comer una bolsa del mundo
        Item papas(TipoItem::PASABOCAS, {50, 0});
        c.comer(papas);
        CHECK(c.estaFortachon() && !papas.estaActivo());
        // volver a comer renueva el tiempo sin duplicar el efecto
        c.agregarItem(TipoItem::PASABOCAS);
        c.usarHabilidad();
        CHECK_NEAR(c.modificadores().fuerza, 2.0, 1e-12);
    });

    seccion("Cartman berrinchudo: rabia 100 → rabieta 6 s", [] {
        Cartman c({0, 0});
        for (int i = 0; i < 4; ++i) c.alSerVisto();                   // 4 × 20 = 80
        CHECK_NEAR(c.getRabia(), 80.0, 1e-9);
        CHECK(!c.estaEnBerrinche());
        c.alSerVisto();                                               // 100
        CHECK(c.estaEnBerrinche());
        CHECK_NEAR(c.getRabia(), 0.0, 1e-9);
        CHECK_NEAR(c.modificadores().velocidad, 1.25, 1e-12);
        CHECK_NEAR(c.modificadores().mu, 0.5, 1e-12);
        CHECK(c.alturaDeSalto() > Cartman({0, 0}).alturaDeSalto());   // salta más alto
        auto ruidos = c.vaciarRuidos();
        CHECK(ruidos.size() == 1 && ruidos[0].tipo == TipoRuido::GRITO);   // grita
        avanzar(c, 5.9);
        CHECK(c.estaEnBerrinche());
        avanzar(c, 0.2);
        CHECK(!c.estaEnBerrinche());
        CHECK_NEAR(c.modificadores().velocidad, 1.0, 1e-9);
        CHECK_NEAR(c.modificadores().mu, 1.0, 1e-9);
        // golpes dan rabia; la rabia se enfría sola
        Cartman d({0, 0});
        d.recibirDanio(1);
        CHECK_NEAR(d.getRabia(), 35.0, 1e-9);
        avanzar(d, 2.0);
        CHECK(d.getRabia() < 35.0);
    });

    seccion("Glotón + berrinche a la vez se combinan y se deshacen", [] {
        Cartman c({0, 0});
        c.agregarItem(TipoItem::PASABOCAS);
        c.usarHabilidad();
        c.hacerBerrinche();
        CHECK_NEAR(c.modificadores().velocidad, 0.7 * 1.25, 1e-12);
        avanzar(c, 6.2);                                              // termina el berrinche, sigue fortachón
        CHECK_NEAR(c.modificadores().velocidad, 0.7, 1e-9);
        avanzar(c, 4.0);
        CHECK_NEAR(c.modificadores().velocidad, 1.0, 1e-9);
        CHECK_NEAR(c.modificadores().mu, 1.0, 1e-9);
    });

    seccion("Butters miedoso: temblor A·e^(−γt)·sen(ωt) y chillido", [] {
        Butters b({0, 0});
        CHECK_NEAR(b.temblorActual(), 0.0, 1e-12);
        b.ponerseNervioso(1000);                                      // lejos: nada
        CHECK_NEAR(b.getNervios(), 0.0, 1e-12);
        b.ponerseNervioso(50);                                        // cerca: nervios = 100·(1 − 50/200) = 75
        CHECK_NEAR(b.getNervios(), 75.0, 1e-9);
        b.actualizar(0.05);
        const double t1 = b.temblorActual();
        CHECK(std::fabs(t1) > 0.05);
        CHECK(std::fabs(t1) <= Const::TEMBLOR_AMPLITUD_MAX * 0.75 + 1e-9);
        for (int i = 0; i < 240 * 3; ++i) b.actualizar(DT);
        CHECK(std::fabs(b.temblorActual()) < 0.005);                  // el temblor se calma (γ)
        CHECK(b.getNervios() < 40.0);
        // nervios al máximo → chilla
        b.ponerseNervioso(0);
        b.actualizar(DT);
        auto r = b.vaciarRuidos();
        CHECK(!r.empty() && r.back().tipo == TipoRuido::GRITO);
    });

    seccion("Butters: el temblor desvía el lanzamiento", [] {
        Butters tranquilo({0, 0}), nervioso({0, 0});
        for (auto* j : {&tranquilo, &nervioso}) { j->setSueloY(0); j->agregarItem(TipoItem::PIEDRA, 3); }
        nervioso.ponerseNervioso(10);
        nervioso.actualizar(0.05);
        auto p1 = tranquilo.lanzarObjeto({1, -1}, 1.0);
        auto p2 = nervioso.lanzarObjeto({1, -1}, 1.0);
        CHECK(p1 && p2);
        CHECK_NEAR(p1->getVelocidad().angulo(), Vector2D(1, -1).angulo(), 1e-9);
        CHECK(std::fabs(p2->getVelocidad().angulo() - p1->getVelocidad().angulo()) > 0.05);
        CHECK(tranquilo.cantidad(TipoItem::PIEDRA) == 2);
        Butters sinPiedras({0, 0});
        CHECK(sinPiedras.lanzarObjeto({1, -1}, 1.0) == nullptr);
    });

    seccion("Butters alter ego: 8 s, sin miedo, alcance ×1,5, grito aturde 2 s", [] {
        Butters b({0, 0});
        b.usarHabilidad();                                            // sin capa: nada
        CHECK(!b.estaAlterEgo());
        b.agregarItem(TipoItem::CAPA_ALUMINIO);
        b.ponerseNervioso(20);
        CHECK(b.getNervios() > 0);
        b.usarHabilidad();
        CHECK(b.estaAlterEgo() && b.estaSinMiedo());
        CHECK_NEAR(b.getNervios(), 0.0, 1e-12);                       // pierde el miedo
        b.ponerseNervioso(20);
        CHECK_NEAR(b.getNervios(), 0.0, 1e-12);                       // y no se pone nervioso
        CHECK_NEAR(b.modificadores().alcance, 1.5, 1e-12);

        Policia cerca({{100, 0}, {500, 0}}), lejos({{900, 0}, {1300, 0}});
        std::vector<Enemigo*> v{&cerca, &lejos};
        CHECK(b.gritoAlterEgo(v) == 1);
        CHECK(cerca.estaAturdido() && !lejos.estaAturdido());
        cerca.actualizar(1.9); CHECK(cerca.estaAturdido());
        cerca.actualizar(0.2); CHECK(!cerca.estaAturdido());          // 2 s

        avanzar(b, 7.9);
        CHECK(b.estaAlterEgo());
        avanzar(b, 0.2);
        CHECK(!b.estaAlterEgo() && !b.estaSinMiedo());                // 8 s
        CHECK_NEAR(b.modificadores().alcance, 1.0, 1e-9);
        CHECK(b.buscarRasgo("Miedoso")->estaActivo());                // el miedo permanente sigue ahí
    });

    seccion("Piedra: glotón la lanza ~2× más lejos; rebota y hace ruido", [] {
        auto alcance = [](bool gloton) {
            Cartman c({0, 0});
            c.setSueloY(0);
            c.agregarItem(TipoItem::PIEDRA, 2);
            if (gloton) { c.agregarItem(TipoItem::PASABOCAS); c.usarHabilidad(); }
            auto p = c.lanzarObjeto({1, -1}, 1.0);
            for (int i = 0; i < 240 * 10 && p->getRebotes() < 1; ++i) p->actualizar(DT);
            return p->getPosicion().x;
        };
        const double normal = alcance(false), fuerte = alcance(true);
        CHECK(fuerte / normal > 1.8 && fuerte / normal < 2.2);

        ProyectilParabolico piedra(TipoProyectil::PIEDRA, {0, 400}, {100, 0}, nullptr, 600);
        for (int i = 0; i < 240 * 3 && !piedra.hayImpactoNuevo(); ++i) piedra.actualizar(DT);
        CHECK(piedra.hayImpactoNuevo());
        EventoRuido e = piedra.generarRuido();
        CHECK(e.tipo == TipoRuido::OBJETO_LANZADO);
        CHECK(e.intensidad >= 0.5 && e.intensidad <= 1.5);
        CHECK(e.alcance() > 90 && e.alcance() < 270);                 // ~180 px nominal
        CHECK_NEAR(piedra.generarRuido().intensidad, 0.0, 1e-12);     // el ruido se consume una vez
        for (int i = 0; i < 240 * 15; ++i) piedra.actualizar(DT);
        CHECK(piedra.estaEnReposo() && piedra.estaActivo());
        // más rápido = más fuerte
        ProyectilParabolico rapida(TipoProyectil::PIEDRA, {0, 100}, {0, 0}, nullptr, 600);
        ProyectilParabolico lenta(TipoProyectil::PIEDRA, {0, 590}, {0, 0}, nullptr, 600);
        for (int i = 0; i < 240 * 3; ++i) { rapida.actualizar(DT); lenta.actualizar(DT); }
        // (comparación con la primera caída)
        ProyectilParabolico r2(TipoProyectil::PIEDRA, {0, 100}, {0, 0}, nullptr, 600);
        ProyectilParabolico l2(TipoProyectil::PIEDRA, {0, 590}, {0, 0}, nullptr, 600);
        while (!r2.hayImpactoNuevo()) r2.actualizar(DT);
        while (!l2.hayImpactoNuevo()) l2.actualizar(DT);
        CHECK(r2.generarRuido().intensidad > l2.generarRuido().intensidad);
    });

    seccion("Paraguas: caída frenada, Butters más lento que Cartman", [] {
        auto velCaida = [](Jugador& j) {
            j.setSueloY(0);
            j.setPosicion({0, -50000});
            j.caer();
            j.agregarItem(TipoItem::PARAGUAS);
            j.actualizar(DT);
            j.abrirParaguas();
            for (int i = 0; i < 240 * 3; ++i) j.actualizar(DT);
            return j.getVelocidad().y;
        };
        Cartman c({0, 0}); Butters b({0, 0});
        const double vc = velCaida(c), vb = velCaida(b);
        CHECK_NEAR(vc, 1.4 * Const::G / Const::COEF_PARAGUAS_B, 0.5);
        CHECK_NEAR(vb, 0.8 * Const::G / Const::COEF_PARAGUAS_B, 0.5);
        CHECK(vb < vc);
        Cartman sin({0, 0});                                          // sin paraguas cae libre
        sin.setSueloY(0); sin.setPosicion({0, -50000}); sin.caer();
        for (int i = 0; i < 240 * 3; ++i) sin.actualizar(DT);
        CHECK(sin.getVelocidad().y > 2.5 * vc);
        Cartman sinItem({0, 0});                                      // sin el ítem no puede abrirlo
        sinItem.caer(); sinItem.abrirParaguas();
        CHECK(!sinItem.tieneParaguasAbierto());
        // al aterrizar se cierra
        Butters t({0, -300});
        t.setSueloY(0); t.caer(); t.agregarItem(TipoItem::PARAGUAS);
        t.actualizar(DT); t.abrirParaguas();
        for (int i = 0; i < 240 * 8 && !t.estaEnSuelo(); ++i) t.actualizar(DT);
        CHECK(t.estaEnSuelo() && !t.tieneParaguasAbierto());
        CHECK_NEAR(t.getPosicion().y, 0.0, 1e-9);
    });

    seccion("Vitrina: Butters 3 golpes, Cartman 2, Cartman fortachón 1", [] {
        auto golpes = [](Jugador& j) {
            Vitrina v({0, 0});
            int n = 0;
            bool rota = false;
            while (!rota && n < 10) { rota = j.golpearVitrina(v); ++n; }
            auto ruidos = j.vaciarRuidos();
            CHECK((int)ruidos.size() == n);
            CHECK(ruidos[0].tipo == TipoRuido::VIDRIO_ROTO);
            CHECK(v.estaRota());
            CHECK_NEAR(v.golpear(5).intensidad, 0.0, 1e-12);          // ya rota: no hace ruido
            return n;
        };
        Butters b({0, 0}); Cartman c({0, 0}), g({0, 0});
        g.agregarItem(TipoItem::PASABOCAS); g.usarHabilidad();
        CHECK(golpes(b) == 3);
        CHECK(golpes(c) == 2);
        CHECK(golpes(g) == 1);
    });

    seccion("Escondite, inventario, ítems y escalera", [] {
        Cartman c({0, 0});
        Escondite arm({0, 0});
        arm.alInteractuar(c);
        CHECK(c.estaEscondido() && arm.estaOcupado() && arm.ocupanteEsSeguro());
        c.mover({1, 0}, 1.0);
        CHECK_NEAR(c.getVelocidad().x, 0.0, 1e-12);                   // escondido no se mueve
        CHECK_NEAR(c.emitirRuido().intensidad, 0.0, 1e-12);
        Cartman otro({0, 0});
        CHECK(!arm.entrar(otro));
        arm.alInteractuar(c);
        CHECK(!c.estaEscondido() && !arm.estaOcupado());

        Item llave(TipoItem::LLAVE, {0, 0}), espada(TipoItem::ESPADA, {0, 0});
        llave.alInteractuar(c);
        CHECK(c.cantidad(TipoItem::LLAVE) == 1 && !llave.estaActivo());
        CHECK(!c.tieneEspada());
        espada.alInteractuar(c);
        CHECK(c.tieneEspada());
        llave.alInteractuar(c);                                       // ya recogida: no se duplica
        CHECK(c.cantidad(TipoItem::LLAVE) == 1);

        Butters b({0, 0});                                            // escalera
        b.setEnEscalera(true);
        b.trepar(-1);
        b.actualizar(1.0);
        CHECK_NEAR(b.getPosicion().y, -Const::VEL_ESCALERA, 1e-9);
        b.actualizar(1.0);                                            // sin seguir presionando no se mueve
        CHECK_NEAR(b.getPosicion().y, -Const::VEL_ESCALERA, 1e-9);
        CHECK(b.getEstado() == EstadoAnimacion::TREPAR);
        b.setEnEscalera(false);
    });

    seccion("Vida: 3 capturas = derrota y no hay acciones muerto", [] {
        Butters b({0, 0});
        b.recibirDanio(1); b.recibirDanio(1);
        CHECK(b.estaVivo() && b.getVida() == 1);
        b.recibirDanio(1);
        CHECK(!b.estaVivo());
        b.actualizar(DT);
        CHECK(b.getEstado() == EstadoAnimacion::MUERTO);
        b.saltar();
        CHECK(b.estaEnSuelo());
        b.curar(2);
        CHECK(!b.estaVivo());
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasEnemigosYObjetos() {
    seccion("Policía: ronda de ida y vuelta a 60 px/s", [] {
        Policia p({{100, 600}, {300, 600}});
        CHECK_NEAR(p.getPosicion().x, 100.0, 1e-9);
        for (int i = 0; i < 4 * 60; ++i) p.actualizar(1.0 / 60);      // 4 s
        CHECK(p.getPosicion().x > 245 && p.getPosicion().x < 265);    // llegó a 300 y ya regresa
        CHECK(!p.estaMirandoDerecha());
        for (int i = 0; i < 60 * 60; ++i) {
            p.actualizar(1.0 / 60);
            CHECK(p.getPosicion().x >= 99.9 && p.getPosicion().x <= 300.1);   // nunca se sale de la ruta
        }
        p.mirarHacia({1000, 600});
        CHECK(p.getDireccionVista() > 0);
        CHECK(p.getAgente() != nullptr);
        MemoriaAgente mem;
        p.conectarMemoria(&mem);
        CHECK(p.getAgente()->aprendizaje.memoria == &mem);
        CHECK_NEAR(p.getAgente()->percepcion.alcanceVision, 160.0, 1e-9);
        CHECK_NEAR(p.getAgente()->aprendizaje.eta, 0.25, 1e-9);
    });

    seccion("Policía: captura solo a ≤ 20 px, no si está escondido", [] {
        Cartman c({110, 600});
        Policia p({{100, 600}, {300, 600}});
        p.setObjetivo(&c);
        CHECK(p.capturar());
        CHECK(c.getVida() == 2);
        c.setPosicion({200, 600});
        CHECK(!p.capturar());
        c.setPosicion({110, 600});
        c.setEscondido(true);
        CHECK(!p.capturar());
        c.setEscondido(false);
        p.aturdir(2.0);                                               // aturdido: no patrulla
        const double x = p.getPosicion().x;
        p.actualizar(1.0);
        CHECK_NEAR(p.getPosicion().x, x, 1e-9);
    });

    seccion("Soldado: bala recta, lata de gas con puntería, recarga", [] {
        Soldado s({0, 600}, /*cadencia=*/2.0);
        Cartman c({400, 600});
        s.setObjetivo(&c);
        auto bala = s.disparar();
        CHECK(bala != nullptr);
        CHECK(s.disparar() == nullptr);                               // recargando
        s.actualizar(0.51);
        CHECK(s.disparar() != nullptr);                               // 2 disparos/s
        for (int i = 0; i < 60; ++i) bala->actualizar(1.0 / 60);
        CHECK(bala->getPosicion().x > 300);                           // viaja en línea recta hacia él
        CHECK_NEAR(bala->getVelocidad().magnitud(), Soldado::VEL_BALA, 1e-6);

        s.actualizar(1.0);
        auto lata = s.lanzarGas(c.getPosicion());
        CHECK(lata != nullptr);
        CHECK(s.getLatasGas() == 2);
        for (int i = 0; i < 240 * 5 && lata->getRebotes() < 1; ++i) lata->actualizar(DT);
        CHECK_NEAR(lata->getPosicion().x, 400.0, 3.0);                // cae donde estaba el jugador
        // la nube: tras la mecha el jugador dentro del radio queda lento 3 s
        ProyectilParabolico gas(TipoProyectil::LATA_GAS, {400, 500}, {0, 0}, nullptr, 600);
        for (int i = 0; i < 240 * 2; ++i) gas.actualizar(DT);
        CHECK(gas.haExplotado());
        CHECK(gas.aplicarEfecto(c));
        CHECK(c.estaConGas());
        c.mover({1, 0}, 1.0);
        CHECK_NEAR(c.getVelocidad().x, 150 * 0.5, 1e-9);
        avanzar(c, 3.1);
        CHECK(!c.estaConGas());

        // atacar(): lejos → lata; cerca → bala
        Soldado s2({0, 600});
        Cartman lejos({1500, 600});
        s2.setObjetivo(&lejos);
        auto a = s2.atacar();
        CHECK(a && a->getTipo() == TipoProyectil::LATA_GAS);
        Soldado s3({0, 600});
        s3.setObjetivo(&c);
        c.setPosicion({300, 600});
        auto b = s3.atacar();
        CHECK(b && b->getTipo() == TipoProyectil::BALA_GOMA);
    });

    seccion("Comandante: 3 fases, error de puntería, refuerzos, granada", [] {
        Comandante cmd({1000, 600});
        Cartman c({600, 600});
        cmd.setObjetivo(&c);
        CHECK(cmd.getFase() == 1);
        CHECK(cmd.llamarRefuerzos().empty());                         // fase 1: sin refuerzos

        auto maxDesviacion = [&](Comandante& k) {
            double peor = 0;
            for (int i = 0; i < 40; ++i) {
                k.actualizar(10.0);
                auto g = k.lanzarGranada(c.getPosicion());
                if (!g) continue;
                for (int j = 0; j < 240 * 5 && g->getRebotes() < 1; ++j) g->actualizar(DT);
                peor = std::max(peor, std::fabs(g->getPosicion().x - 600.0));
            }
            return peor;
        };
        const double d1 = maxDesviacion(cmd);
        CHECK(d1 <= Comandante::errorParaFase(1) + 3.0);
        CHECK(d1 > 40.0);                                             // en la fase 1 falla bastante

        cmd.recibirDanio(1);                                          // le cayeron encima: fase 2
        CHECK(cmd.getFase() == 2);
        auto ref = cmd.llamarRefuerzos();
        CHECK(ref.size() == 2);
        CHECK(cmd.llamarRefuerzos().empty());                         // una llamada por fase
        CHECK(ref[0]->getObjetivo() == &c);

        cmd.recibirDanio(1);                                          // fase 3: más puntería y más seguido
        CHECK(cmd.getFase() == 3);
        CHECK(cmd.getErrorPunteria() < Comandante::errorParaFase(2));
        CHECK(Comandante::cadenciaParaFase(3) > Comandante::cadenciaParaFase(1));
        const double d3 = maxDesviacion(cmd);
        CHECK(d3 <= Comandante::errorParaFase(3) + 3.0);
        CHECK(!cmd.estaDerrotado());
        cmd.recibirDanio(1);                                          // tercera caída encima
        CHECK(cmd.estaDerrotado());
        CHECK(dynamic_cast<Soldado*>(&cmd) != nullptr);               // hereda de Soldado

        // granada: explota al acabarse la mecha, aturde y hace daño dentro del radio (una sola vez)
        ProyectilParabolico g(TipoProyectil::GRANADA, {600, 500}, {0, 0}, nullptr, 600);
        for (int i = 0; i < 240 * 1; ++i) g.actualizar(DT);
        CHECK(!g.haExplotado());
        for (int i = 0; i < 240 * 1.2; ++i) g.actualizar(DT);
        CHECK(g.haExplotado());
        CHECK(g.aplicarEfecto(c));
        CHECK(c.estaAturdido() && c.getVida() == 2);
        CHECK(!g.aplicarEfecto(c));
        c.mover({1, 0}, 1.0);
        CHECK_NEAR(c.getVelocidad().x, 0.0, 1e-9);                    // aturdido no camina
    });

    seccion("Candelabro: la luz se mueve y se detiene; un golpe la reaviva", [] {
        Candelabro cand({1000, 40}, 160, 8 * PI / 180);
        const Vector2D l0 = cand.posicionLuz();
        CHECK_NEAR(l0.x, 1000 + 160 * std::sin(8 * PI / 180), 1e-6);
        CHECK(cand.iluminaA({l0.x + 50, l0.y}));
        CHECK(!cand.iluminaA({l0.x + 500, l0.y}));
        double minX = l0.x, maxX = l0.x;
        for (int i = 0; i < 240 * 6; ++i) {
            cand.actualizar(DT);
            minX = std::min(minX, cand.posicionLuz().x); maxX = std::max(maxX, cand.posicionLuz().x);
        }
        CHECK(minX < 1000 && maxX > 1000);                            // va y viene
        for (int i = 0; i < 240 * 40; ++i) cand.actualizar(DT);
        CHECK_NEAR(cand.posicionLuz().x, 1000.0, 0.5);                // se detiene colgando recto
        CHECK_NEAR(cand.posicionLuz().y, 40.0 + 160.0, 0.5);
        cand.golpear(0.3);
        CHECK_NEAR(std::fabs(cand.anguloActual()), 0.3, 0.01);
    });

    seccion("Reflector: haz que gira y se acelera con la alarma", [] {
        Reflector r({1155, 958}, {40, 40}, 0.6, 0.4);
        const Vector2D eje = r.eje();
        CHECK_NEAR(eje.x, 1195.0, 1e-9);
        CHECK(r.iluminaA({eje.x + 200, eje.y}));                      // el haz apunta a +x
        CHECK(!r.iluminaA({eje.x - 200, eje.y}));
        CHECK(!r.iluminaA({eje.x + 600, eje.y}));                     // fuera del alcance
        CHECK(!r.iluminaA({eje.x + 200, eje.y + 150}));               // fuera del cono
        for (int i = 0; i < 240 * 5; ++i) r.actualizar(DT);
        CHECK_NEAR(r.anguloHaz(), 3.0, 1e-6);
        r.iniciarAlarma();
        for (int i = 0; i < 240 * 5; ++i) r.actualizar(DT);
        CHECK_NEAR(r.omegaActual(), 0.6 + 0.4 * 5, 1e-9);
        r.terminarAlarma();
        for (int i = 0; i < 240 * 10; ++i) r.actualizar(DT);
        CHECK_NEAR(r.omegaActual(), 0.6, 1e-9);
    });

    seccion("Toldo: trampolín; más hundimiento con Cartman; salto a tiempo = más alto", [] {
        struct R { double comp, salida, pico; };
        auto rebote = [](Jugador& j, bool saltoAPunto) {
            j.setPosicion({100, 400});
            j.setSueloY(1000);
            j.caer();
            Toldo t(Rectangulo(50, 600, 120, 12));
            bool contacto = false, saltoHecho = false, solto = false;
            double pico = 1e9, salida = 0;
            for (int i = 0; i < 240 * 8; ++i) {
                j.actualizar(DT);
                t.actualizar(DT);
                if (!contacto && !j.estaEnSuelo() && j.getPosicion().y >= 600 && j.getVelocidad().y > 0) {
                    t.impulsar(j);
                    contacto = true;
                }
                if (contacto && saltoAPunto && !saltoHecho && t.hayContacto() &&
                    t.getResorte().velocidadActual() <= 0 && t.getResorte().elongacion() > 5) {
                    t.registrarSalto();                                // salta justo cuando está más hundido
                    saltoHecho = true;
                }
                if (contacto && !t.hayContacto() && !solto) { solto = true; salida = j.getVelocidad().y; }
                if (solto) pico = std::min(pico, j.getPosicion().y);
                if (solto && j.estaEnSuelo()) break;
            }
            return R{t.getResorte().elongacionMaxima(), salida, pico};
        };
        Cartman c({0, 0}); Butters b({0, 0}), b2({0, 0});
        R rc = rebote(c, false), rb = rebote(b, false);
        CHECK(rc.comp > rb.comp);                                     // el más pesado hunde más el toldo
        CHECK(rc.salida < 0 && rb.salida < 0);                        // sale hacia arriba
        CHECK(rc.pico < 600 - 30);                                    // rebota por encima del toldo
        Cartman c2({0, 0});
        R rj = rebote(c2, true);
        CHECK(rj.pico < rc.pico - 100);                               // saltar a tiempo sale mucho más alto
        CHECK(rj.pico < 600 - 200);
        (void)b2;
    });
}

// ------------------------------------------------------------------------------------------
static void pruebasEasterEgg() {
    // Las pruebas de la regla ORIGINAL (ambos niveles en tiempo récord) fijan ese modo, sea cual sea el modo por
    // defecto del juego (Const::MODO_EASTER_EGG_POR_DEFECTO), y al final lo restauran.
    const ModoEasterEgg modoPrevio = ProgresoSecreto::modo();
    ProgresoSecreto::setModo(ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO);

    seccion("Easter egg: récords por nivel", [] {
        CHECK_NEAR(ProgresoSecreto::tiempoRecord(1), 120.0, 1e-12);
        CHECK_NEAR(ProgresoSecreto::tiempoRecord(2), 60.0, 1e-12);
        CHECK(ProgresoSecreto::esTiempoRecord(1, 120.0));
        CHECK(!ProgresoSecreto::esTiempoRecord(1, 120.1));
        CHECK(!ProgresoSecreto::esTiempoRecord(3, 1.0));
    });

    seccion("Easter egg: se desbloquea SI Y SOLO SI ambos niveles son récord", [] {
        {   // ambos récord → sí
            ProgresoSecreto p;
            p.iniciarPartida();
            auto r1 = p.registrarNivel(1, true, 100);
            CHECK(r1.esRecord && !p.dictadorDesbloqueado());
            auto r2 = p.registrarNivel(2, true, 55);
            CHECK(r2.esRecord && p.dictadorDesbloqueado());
        }
        {   // solo el nivel 1 en récord → no
            ProgresoSecreto p;
            p.registrarNivel(1, true, 100);
            p.registrarNivel(2, true, 61);
            CHECK(!p.dictadorDesbloqueado());
        }
        {   // solo el nivel 2 en récord → no
            ProgresoSecreto p;
            p.registrarNivel(1, true, 121);
            p.registrarNivel(2, true, 30);
            CHECK(!p.dictadorDesbloqueado());
        }
        {   // tiempo rápido pero NO completado (perdió) → no
            ProgresoSecreto p;
            auto r = p.registrarNivel(1, false, 10);
            CHECK(!r.esRecord);
            p.registrarNivel(2, true, 30);
            CHECK(!p.dictadorDesbloqueado());
        }
        {   // récord en N2 sin haber hecho N1 → no
            ProgresoSecreto p;
            p.registrarNivel(2, true, 30);
            CHECK(!p.dictadorDesbloqueado());
        }
        {   // rehacer el N1 lento en la misma partida invalida el N2 anterior
            ProgresoSecreto p;
            p.registrarNivel(1, true, 100);
            p.registrarNivel(2, true, 100);       // N2 no récord
            p.registrarNivel(1, true, 90);        // rehace N1 (récord)
            p.registrarNivel(2, true, 50);        // N2 récord → desbloquea
            CHECK(p.dictadorDesbloqueado());
            ProgresoSecreto q;
            q.registrarNivel(1, true, 100);
            q.registrarNivel(2, true, 50);
            q.registrarNivel(1, true, 200);       // lo rehace lento: ya no vale el N2 viejo
            CHECK(q.dictadorDesbloqueado());      // pero ya se había ganado: el desbloqueo no se pierde
            ProgresoSecreto r;
            r.registrarNivel(1, true, 100);
            r.registrarNivel(1, true, 200);       // N1 lento
            r.registrarNivel(2, true, 50);
            CHECK(!r.dictadorDesbloqueado());
        }
        {   // el desbloqueo persiste al iniciar partida nueva y al guardar/cargar
            ProgresoSecreto p;
            p.registrarNivel(1, true, 100);
            p.registrarNivel(2, true, 50);
            p.iniciarPartida();
            CHECK(p.dictadorDesbloqueado());
            CHECK(!p.resultadoActual(1).completado);
            ProgresoSecreto q = ProgresoSecreto::deserializar(p.serializar());
            CHECK(q.dictadorDesbloqueado());
            CHECK(!ProgresoSecreto::deserializar("dictador=0").dictadorDesbloqueado());
        }
    });

    seccion("Easter egg: es secreto y solo de Cartman", [] {
        ProgresoSecreto p;
        CHECK(p.skinsDisponibles(TipoPersonaje::CARTMAN).size() == 1);    // no aparece antes de tiempo
        CHECK(!p.puedeUsar(TipoPersonaje::CARTMAN, SkinPersonaje::DICTADOR));
        Cartman c({0, 0});
        CHECK(!c.equiparSkin(SkinPersonaje::DICTADOR, p));
        CHECK(c.getSkin() == SkinPersonaje::NORMAL && c.claveSprite() == "cartman");

        p.registrarNivel(1, true, 100);
        p.registrarNivel(2, true, 50);
        CHECK(p.skinsDisponibles(TipoPersonaje::CARTMAN).size() == 2);
        CHECK(p.skinsDisponibles(TipoPersonaje::BUTTERS).size() == 1);    // Butters nunca lo tiene
        CHECK(!p.puedeUsar(TipoPersonaje::BUTTERS, SkinPersonaje::DICTADOR));
        CHECK(c.equiparSkin(SkinPersonaje::DICTADOR, p));
        CHECK(c.claveSprite() == "cartman_dictador");
        CHECK(c.equiparSkin(SkinPersonaje::NORMAL, p));
        CHECK(c.claveSprite() == "cartman");
    });

    seccion("Easter egg: el tiempo incluye las penalizaciones del Nivel 1", [] {
        NivelInfiltracion n;
        n.getReloj().actualizar(90);                 // 90 s jugados
        CHECK(!n.registrarCaptura());                // +20 s → 110 s
        n.marcarCompletado();
        CHECK_NEAR(n.tiempoEmpleado(), 110.0, 1e-9);
        CHECK(n.resultado().esRecord);               // 110 ≤ 120

        NivelInfiltracion m;
        m.getReloj().actualizar(105);
        m.registrarCaptura();                        // 125 s
        m.marcarCompletado();
        CHECK(!m.resultado().esRecord);              // la captura le costó el récord

        NivelInfiltracion k;
        k.registrarCaptura(); k.registrarCaptura();
        CHECK(k.registrarCaptura());                 // 3.ª captura = derrota
        CHECK(!k.resultado().completado);

        NivelHuida h;
        h.getReloj().actualizar(55);
        h.marcarCompletado();
        CHECK(h.resultado().esRecord && h.getNumero() == 2);
        CHECK(h.getCamara().getModo() == ModoVista::SCROLL_HORIZONTAL);
        CHECK(n.getCamara().getModo() == ModoVista::SALA_FIJA);
    });

    seccion("Easter egg: flujo completo con GestorJuego", [] {
        GestorJuego g;
        g.seleccionarPersonaje(TipoPersonaje::CARTMAN);
        CHECK(!g.elegirSkin(SkinPersonaje::DICTADOR));                // bloqueado
        {
            auto j = g.crearJugadorElegido({260, 1360});
            auto* c = dynamic_cast<Cartman*>(j.get());
            CHECK(c && c->getSkin() == SkinPersonaje::NORMAL);
        }
        g.iniciarPartidaNueva();
        g.terminarNivel(1, true, 100);
        CHECK(!g.consumirAvisoDesbloqueo());
        g.terminarNivel(2, true, 55);
        CHECK(g.getProgreso().dictadorDesbloqueado());
        CHECK(g.consumirAvisoDesbloqueo());                           // avisa una sola vez
        CHECK(!g.consumirAvisoDesbloqueo());
        CHECK(g.getEstado() == EstadoJuego::VICTORIA);
        CHECK(g.elegirSkin(SkinPersonaje::DICTADOR));
        auto j = g.crearJugadorElegido({260, 1360});
        auto* c = dynamic_cast<Cartman*>(j.get());
        CHECK(c && c->claveSprite() == "cartman_dictador");

        g.seleccionarPersonaje(TipoPersonaje::BUTTERS);
        CHECK(dynamic_cast<Butters*>(g.crearJugadorElegido({0, 0}).get()) != nullptr);

        GestorJuego h;                                                // perder no desbloquea
        h.iniciarPartidaNueva();
        h.terminarNivel(1, false, 20);
        CHECK(h.getEstado() == EstadoJuego::DERROTA);
        CHECK(!h.getProgreso().dictadorDesbloqueado());
        CHECK_NEAR(h.getMemoriaGuardias().pDistraccion, 0.2, 1e-12);
    });

    // ---- regla TEMPORAL: basta con completar el Nivel 1 (hasta que se implemente el juego completo) ----
    ProgresoSecreto::setModo(ModoEasterEgg::TEMPORAL_SOLO_NIVEL1);
    seccion("Easter egg TEMPORAL: completar solo el Nivel 1 lo desbloquea (no hace falta récord ni Nivel 2)", [] {
        {
            ProgresoSecreto p; p.iniciarPartida();
            auto r = p.registrarNivel(1, true, 200);                   // lento, pero completado
            CHECK(r.completado && !r.esRecord);
            CHECK(p.dictadorDesbloqueado() == !Const::EASTER_EGG_TEMPORAL_EXIGE_RECORD);
        }
        {
            ProgresoSecreto p; p.iniciarPartida();
            p.registrarNivel(1, true, 100);
            CHECK(p.dictadorDesbloqueado());
        }
        {
            ProgresoSecreto p; p.iniciarPartida();                     // perder no desbloquea
            p.registrarNivel(1, false, 10);
            CHECK(!p.dictadorDesbloqueado());
            p.registrarNivel(2, true, 30);                             // el Nivel 2 solo no cuenta en este modo
            CHECK(!p.dictadorDesbloqueado());
        }
        {
            ProgresoSecreto p; p.iniciarPartida();
            p.registrarNivel(1, true, 100);
            CHECK(p.puedeUsar(TipoPersonaje::CARTMAN, SkinPersonaje::DICTADOR));
            CHECK(!p.puedeUsar(TipoPersonaje::BUTTERS, SkinPersonaje::DICTADOR));   // solo es de Cartman
            CHECK(p.skinsDisponibles(TipoPersonaje::BUTTERS).size() == 1);
        }
    });
    seccion("Easter egg: el archivo guardado solo vale con la regla con la que se ganó", [] {
        ProgresoSecreto p; p.iniciarPartida();
        p.registrarNivel(1, true, 100);
        const std::string guardado = p.serializar();                   // «dictador=1;modo=T»
        CHECK(guardado.find("dictador=1") != std::string::npos && guardado.find("modo=T") != std::string::npos);
        CHECK(ProgresoSecreto::deserializar(guardado).dictadorDesbloqueado());
        ProgresoSecreto::setModo(ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO);
        CHECK(!ProgresoSecreto::deserializar(guardado).dictadorDesbloqueado());   // al endurecer la regla, no se arrastra
        ProgresoSecreto::setModo(ModoEasterEgg::TEMPORAL_SOLO_NIVEL1);
        CHECK(!ProgresoSecreto::deserializar("dictador=0;modo=T").dictadorDesbloqueado());
        CHECK(!ProgresoSecreto::deserializar("").dictadorDesbloqueado());
    });
    seccion("Easter egg TEMPORAL: flujo con GestorJuego (aviso una sola vez)", [] {
        GestorJuego g;
        g.seleccionarPersonaje(TipoPersonaje::CARTMAN);
        CHECK(!g.elegirSkin(SkinPersonaje::DICTADOR));
        g.iniciarPartidaNueva();
        g.terminarNivel(1, true, 150);
        CHECK(g.getProgreso().dictadorDesbloqueado() || Const::EASTER_EGG_TEMPORAL_EXIGE_RECORD);
        if (g.getProgreso().dictadorDesbloqueado()) {
            CHECK(g.consumirAvisoDesbloqueo() && !g.consumirAvisoDesbloqueo());
            CHECK(g.elegirSkin(SkinPersonaje::DICTADOR));
        }
    });

    ProgresoSecreto::setModo(modoPrevio);
}

int main() {
    std::cout << "Pruebas de la capa lógica\n";
    std::cout << "[Núcleo]\n";             pruebasNucleo();
    std::cout << "[Física]\n";             pruebasFisica();
    std::cout << "[Personajes y rasgos]\n"; pruebasPersonajes();
    std::cout << "[Enemigos y objetos]\n"; pruebasEnemigosYObjetos();
    std::cout << "[Easter egg]\n";         pruebasEasterEgg();
    std::cout << "\n" << g_checks << " verificaciones, " << g_fallos << " fallos\n";
    return g_fallos == 0 ? 0 : 1;
}
