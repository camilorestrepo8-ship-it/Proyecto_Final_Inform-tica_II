// Pruebas del sonido (sin Qt): catálogo y archivos de assets/sonidos, efectos que produce cada evento de los dos
// niveles, bucles y música según el momento del juego, sonidos de los menús, pausa y tecla M (silencio).
// La capa Qt (AudioQt) solo reproduce lo que aquí se comprueba. Salida: 0 si todo pasa, 1 si algo falla.
// Uso: pruebas_sonido [carpeta_assets]
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "gui/Recursos.h"
#include "juego/Aplicacion.h"
#include "niveles/Nivel.h"
#include "nucleo/Archivo.h"
#include "nucleo/ProgresoSecreto.h"
#include "nucleo/Sonidos.h"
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

static void seccion(const std::string& nombre, const std::function<void()>& f) {
    g_seccion = nombre;
    const int antes = g_fallos;
    f();
    std::cout << (g_fallos == antes ? "  ok   " : "  FALLO ") << nombre << "\n";
}

static std::string g_assets = ASSETS_DIR;
static const double DT = 1.0 / 120.0;

// Cuenta los efectos que un nivel (o la Aplicación) va soltando.
struct Oido {
    std::map<Sonido, int> veces;
    std::map<Sonido, double> volMax;
    void oir(const std::vector<EventoSonido>& evs) {
        for (const EventoSonido& e : evs) { ++veces[e.id]; volMax[e.id] = std::max(volMax[e.id], e.volumen); }
    }
    int n(Sonido s) const { auto it = veces.find(s); return it == veces.end() ? 0 : it->second; }
    double v(Sonido s) const { auto it = volMax.find(s); return it == volMax.end() ? 0.0 : it->second; }
    void limpiar() { veces.clear(); volMax.clear(); }
};

// Expone el cálculo de volumen por distancia (protegido) para probarlo.
struct N1Prueba : NivelInfiltracion { using NivelInfiltracion::volumenPorDistancia; };

struct Fix1 {
    MemoriaAgente mem;
    N1Prueba n;
    Jugador* j = nullptr;
    Oido oido;
    explicit Fix1(bool cartman = true, bool guardias = false) {
        std::unique_ptr<Jugador> p;
        if (cartman) p = std::make_unique<Cartman>(Vector2D()); else p = std::make_unique<Butters>(Vector2D());
        j = p.get();
        std::string err;
        if (!n.inicializar(g_assets + "/json/nivel1_colisiones.json", std::move(p), &mem, &err)) { std::cout << "  NO CARGÓ: " << err << "\n"; ++g_fallos; }
        n.setGuardiasActivos(guardias);
    }
    void paso(const EntradaJugador& in = {}) { n.actualizar(DT, in); oido.oir(n.tomarSonidos()); }
    void avanzar(double s, const EntradaJugador& in = {}) { for (double t = 0; t < s; t += DT) paso(in); }
    void ir(double x, double y, double espera = 0.3) { n.teletransportarJugador({x, y}); avanzar(espera); }
    EstadoAudio audio() const { EstadoAudio a; n.estadoAudio(a); return a; }
};

struct Fix2 {
    NivelHuida n;
    Oido oido;
    explicit Fix2(bool cartman = true, bool enemigos = false, bool frente = false) {
        std::unique_ptr<Jugador> p;
        if (cartman) p = std::make_unique<Cartman>(Vector2D()); else p = std::make_unique<Butters>(Vector2D());
        std::string err;
        if (!n.inicializar(g_assets + "/json/nivel2_colisiones.json", std::move(p), &err)) { std::cout << "  NO CARGÓ: " << err << "\n"; ++g_fallos; }
        n.setEnemigosActivos(enemigos);
        n.setFrenteActivo(frente);
    }
    Jugador& j() { return *n.getJugador(); }
    void paso(const EntradaJugador& in = {}) { n.actualizar(DT, in); oido.oir(n.tomarSonidos()); }
    void avanzar(double s, const EntradaJugador& in = {}) { for (double t = 0; t < s; t += DT) paso(in); }
    EstadoAudio audio() const { EstadoAudio a; n.estadoAudio(a); return a; }
};

static EntradaJugador eje(double x) { EntradaJugador e; e.ejeX = x; return e; }

// ---------------------------------------------------------------------------------------------- archivos
struct InfoWav { bool ok = false; int formato = 0, canales = 0, bits = 0; std::uint32_t frecuencia = 0; double segundos = 0.0; };

static InfoWav leerWav(const std::string& ruta) {
    InfoWav w;
    std::ifstream f(rutaArchivo(ruta), std::ios::binary);
    if (!f) return w;
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto u32 = [&](std::size_t i) { return std::uint32_t(d[i]) | std::uint32_t(d[i + 1]) << 8 | std::uint32_t(d[i + 2]) << 16 | std::uint32_t(d[i + 3]) << 24; };
    auto u16 = [&](std::size_t i) { return int(d[i]) | int(d[i + 1]) << 8; };
    if (d.size() < 44 || std::string(d.begin(), d.begin() + 4) != "RIFF" || std::string(d.begin() + 8, d.begin() + 12) != "WAVE") return w;
    std::size_t i = 12;
    std::uint32_t bytesDatos = 0;
    while (i + 8 <= d.size()) {
        const std::string id(d.begin() + i, d.begin() + i + 4);
        const std::uint32_t tam = u32(i + 4);
        if (id == "fmt ") { w.formato = u16(i + 8); w.canales = u16(i + 10); w.frecuencia = u32(i + 12); w.bits = u16(i + 22); }
        if (id == "data") bytesDatos = tam;
        i += 8 + tam + (tam & 1);
    }
    if (w.canales > 0 && w.bits > 0 && w.frecuencia > 0)
        w.segundos = bytesDatos / double(w.canales * (w.bits / 8) * w.frecuencia);
    w.ok = bytesDatos > 0;
    return w;
}

static void pruebasArchivos() {
    Recursos rec;
    rec.cargar(g_assets);
    seccion("Catálogo: todos los sonidos y músicas están en assets/sonidos", [&] {
        const auto faltan = rec.sonidosFaltantes();
        for (const auto& f : faltan) std::cout << "    falta " << f << "\n";
        CHECK(faltan.empty());
        CHECK(rec.rutaSonido("no/existe.wav").empty());                    // un archivo que no está no suena (no falla)
    });
    seccion("Catálogo: nombres y archivos únicos, volúmenes en (0, 1] y al menos una voz", [] {
        std::set<std::string> nombres, archivos;
        for (std::size_t i = 0; i < N_SONIDOS; ++i) {
            const Sonido s = static_cast<Sonido>(i);
            nombres.insert(sonidos::nombre(s));
            archivos.insert(sonidos::archivo(s));
            CHECK(sonidos::volumenBase(s) > 0.0 && sonidos::volumenBase(s) <= 1.0);
            CHECK(sonidos::voces(s) >= 1 && sonidos::voces(s) <= 4);
        }
        for (std::size_t i = 0; i < N_BUCLES; ++i) {
            nombres.insert(sonidos::nombre(static_cast<Bucle>(i)));
            archivos.insert(sonidos::archivo(static_cast<Bucle>(i)));
        }
        CHECK(nombres.size() == N_SONIDOS + N_BUCLES && archivos.size() == N_SONIDOS + N_BUCLES);
        CHECK(N_SONIDOS + N_BUCLES == 38);                                 // 38 efectos + 7 pistas = los 45 archivos recibidos
        CHECK(sonidos::archivo(Musica::NINGUNA) == nullptr);
        CHECK(sonidos::musicaEnBucle(Musica::NIVEL1) && !sonidos::musicaEnBucle(Musica::VICTORIA) && !sonidos::musicaEnBucle(Musica::DERROTA));
    });
    seccion("Efectos: WAV PCM 16 bits a 44,1 kHz (lo que lee QSoundEffect), cortos", [&] {
        for (std::size_t i = 0; i < N_SONIDOS; ++i) {
            const Sonido s = static_cast<Sonido>(i);
            const InfoWav w = leerWav(rec.rutaSonido(sonidos::archivo(s)));
            const bool bien = w.ok && w.formato == 1 && w.bits == 16 && w.frecuencia == 44100 && w.segundos > 0.04 && w.segundos <= 6.0;
            if (!bien) std::cout << "    " << sonidos::archivo(s) << ": formato " << w.formato << ", " << w.bits << " bits, " << w.frecuencia << " Hz, " << w.segundos << " s\n";
            CHECK(bien);
        }
    });
    seccion("Bucles: WAV de 1,5 a 6 s (se repiten sin corte)", [&] {
        for (std::size_t i = 0; i < N_BUCLES; ++i) {
            const InfoWav w = leerWav(rec.rutaSonido(sonidos::archivo(static_cast<Bucle>(i))));
            CHECK(w.ok && w.formato == 1 && w.frecuencia == 44100 && w.segundos >= 1.5 && w.segundos <= 6.0);
        }
    });
    seccion("Música: MP3 de verdad (cabecera ID3 o cuadro MPEG)", [&] {
        for (Musica m : {Musica::MENU, Musica::NIVEL1, Musica::ALARMA, Musica::NIVEL2, Musica::COMANDANTE, Musica::VICTORIA, Musica::DERROTA}) {
            std::ifstream f(rutaArchivo(rec.rutaSonido(sonidos::archivo(m))), std::ios::binary);
            unsigned char c[3] = {0, 0, 0};
            f.read(reinterpret_cast<char*>(c), 3);
            const bool id3 = c[0] == 'I' && c[1] == 'D' && c[2] == '3';
            const bool mpeg = c[0] == 0xFF && (c[1] & 0xE0) == 0xE0;
            CHECK(f && (id3 || mpeg));
        }
    });
}

// ---------------------------------------------------------------------------------------------- jugador
static void pruebasJugador() {
    seccion("Pasos al caminar (más suaves agachado); salto y aterrizaje", [] {
        Fix1 f(false);                                                      // Butters
        f.ir(400, 1360);
        f.oido.limpiar();
        f.avanzar(1.2, eje(1));
        CHECK(f.oido.n(Sonido::PASOS) >= 2);
        const double fuerte = f.oido.v(Sonido::PASOS);
        f.oido.limpiar();
        EntradaJugador ag = eje(-1); ag.abajo = true;
        f.avanzar(1.5, ag);
        CHECK(f.oido.n(Sonido::PASOS) >= 1 && f.oido.v(Sonido::PASOS) < fuerte);
        f.avanzar(0.3);
        f.oido.limpiar();
        EntradaJugador s; s.saltar = true;
        f.paso(s);
        f.avanzar(1.2);
        CHECK(f.oido.n(Sonido::SALTO) == 1 && f.oido.n(Sonido::ATERRIZAJE) == 1);
    });
    seccion("Quieto no suena nada; teletransportarse no cuenta como pasos", [] {
        Fix1 f;
        f.ir(400, 1360, 0.5);
        f.oido.limpiar();
        f.avanzar(1.0);
        CHECK(f.oido.veces.empty());
        f.n.teletransportarJugador({900, 1360});
        f.avanzar(0.2);
        CHECK(f.oido.n(Sonido::PASOS) == 0);
    });
    seccion("Armario: suena al entrar y al salir", [] {
        Fix1 f;
        f.ir(2100, 1360);
        EntradaJugador e; e.interactuar = true;
        f.paso(e); f.avanzar(0.1);
        f.paso(e); f.avanzar(0.1);
        CHECK(f.oido.n(Sonido::ARMARIO) == 2);
    });
    seccion("Rasgos: Cartman come papas y hace rabieta; Butters grita como el Profesor Caos", [] {
        Fix1 c(true);
        c.j->agregarItem(TipoItem::PASABOCAS);
        EntradaJugador q; q.habilidad = true;
        c.paso(q); c.avanzar(0.1);
        CHECK(c.oido.n(Sonido::CARTMAN_COME) == 1);
        dynamic_cast<Cartman*>(c.j)->acumularRabia(Const::RABIA_MAX);
        c.avanzar(0.1);
        CHECK(c.oido.n(Sonido::CARTMAN_RABIETA) == 1);
        Fix1 b(false);
        b.j->agregarItem(TipoItem::CAPA_ALUMINIO);
        b.paso(q); b.avanzar(0.1);
        CHECK(b.oido.n(Sonido::BUTTERS_GRITO) == 1);
    });
}

// ---------------------------------------------------------------------------------------------- Nivel 1
static void pruebasNivel1() {
    seccion("Nivel 1: llave, puerta y vitrina (dos golpes y el vidrio roto)", [] {
        Fix1 f(false);
        f.ir(3772, 1360);
        EntradaJugador e; e.interactuar = true;
        f.paso(e);
        CHECK(f.oido.n(Sonido::PUERTA_LLAVE) == 0);                         // sin llave no abre
        f.ir(4730, 584);
        CHECK(f.oido.n(Sonido::RECOGER) >= 1);
        f.ir(3772, 1360);
        f.paso(e);
        CHECK(f.oido.n(Sonido::PUERTA_LLAVE) == 1);
        f.ir(4430, 1360);
        for (int g = 0; g < 6 && !f.n.getVitrina()->estaRota(); ++g) { f.paso(e); f.avanzar(0.5); }
        CHECK(f.oido.n(Sonido::VIDRIO_GOLPE) == 2 && f.oido.n(Sonido::VIDRIO_ROTO) == 1);
    });
    seccion("Nivel 1: lanzar una piedra suena y su rebote también", [] {
        Fix1 f;
        f.ir(400, 1360);
        f.j->agregarItem(TipoItem::PIEDRA);
        EntradaJugador a; a.apuntando = true; a.mundoMouse = Vector2D(800, 1200);
        f.avanzar(0.4, a);
        EntradaJugador l; l.lanzar = true; l.mundoMouse = a.mundoMouse;
        f.paso(l);
        f.avanzar(2.0);
        CHECK(f.oido.n(Sonido::LANZAR) == 1);
        CHECK(f.oido.n(Sonido::PIEDRA_REBOTE) >= 1);
    });
    seccion("Nivel 1: música normal; con la alarma cambia la música y suena la sirena", [] {
        Fix1 f;
        EstadoAudio a = f.audio();
        CHECK(a.musica == Musica::NIVEL1 && a.bucle(Bucle::ALARMA) == 0.0 && a.bucle(Bucle::RELOJ) == 0.0);
        f.n.forzarAlarma({400, 1360});
        a = f.audio();
        CHECK(a.musica == Musica::ALARMA && a.bucle(Bucle::ALARMA) == 1.0);
    });
    seccion("Nivel 1: el tic-tac del reloj aparece en los últimos 30 s y sube", [] {
        Fix1 f;
        f.n.penalizar(Const::DURACION_NIVEL1 - 28.0);
        const double v1 = f.audio().bucle(Bucle::RELOJ);
        f.avanzar(10.0);
        const double v2 = f.audio().bucle(Bucle::RELOJ);
        CHECK(v1 > 0.4 && v2 > v1 && v2 <= 1.0);
    });
    seccion("Nivel 1: el guardia avisa («¡!») y la captura suena", [] {
        Fix1 f(true, true);
        f.ir(900, 1360, 0.0);
        double t = 0;
        while (f.n.getCapturas() == 0 && t < 6.0) { f.avanzar(1.0 / 60); t += 1.0 / 60; }
        CHECK(f.n.getCapturas() == 1);
        CHECK(f.oido.n(Sonido::CAPTURA) == 1);
        CHECK(f.oido.n(Sonido::GUARDIA_ALERTA) + f.oido.n(Sonido::GUARDIA_SOSPECHA) >= 1);
    });
    seccion("Volumen por distancia: lleno en pantalla, se apaga lejos (otra sala no se oye)", [] {
        Fix1 f;
        const Rectangulo v = f.n.getCamara().getVentana();
        CHECK(f.n.volumenPorDistancia(v.centro()) == 1.0);
        CHECK(std::fabs(f.n.volumenPorDistancia(Vector2D(v.derecha() + 325.0, v.centro().y)) - 0.5) < 1e-9);
        CHECK(f.n.volumenPorDistancia(Vector2D(v.derecha() + 700.0, v.centro().y)) == 0.0);
    });
    seccion("Nivel 1: al terminar callan los bucles", [] {
        Fix1 f;
        f.n.forzarAlarma({400, 1360});
        f.n.forzarFinParaPruebas(EstadoNivel1::DERROTA_TIEMPO);
        const EstadoAudio a = f.audio();
        double suma = 0; for (double b : a.bucles) suma += b;
        CHECK(suma == 0.0);
    });
}

// ---------------------------------------------------------------------------------------------- Nivel 2
static void pruebasNivel2() {
    seccion("Nivel 2: los soldados disparan (y el golpe se oye)", [] {
        Fix2 f(true, true);
        f.n.teletransportarJugador({2420, 600});
        f.avanzar(5.0);
        CHECK(f.oido.n(Sonido::DISPARO) >= 1);
        CHECK(f.oido.n(Sonido::GOLPE_JUGADOR) >= 1);
    });
    seccion("Nivel 2: latas de gas: lanzamiento, mecha, rebote y nube", [] {
        Fix2 f(true, true);
        f.n.teletransportarJugador({900, 600});
        double mecha = 0, gas = 0;
        for (int i = 0; i < 120 * 6; ++i) {
            f.paso();
            const EstadoAudio a = f.audio();
            mecha = std::max(mecha, a.bucle(Bucle::MECHA));
            gas = std::max(gas, a.bucle(Bucle::GAS));
        }
        CHECK(f.oido.n(Sonido::LANZAR) >= 1);
        CHECK(mecha > 0.5 && gas > 0.5);
        CHECK(f.oido.n(Sonido::LATA_REBOTE) >= 1);
    });
    seccion("Nivel 2: toldo (boing), paraguas, agua (splash) y barricada", [] {
        Fix2 t;
        t.n.teletransportarJugador({410, 400});
        t.avanzar(3.0);
        CHECK(t.oido.n(Sonido::TOLDO_REBOTE) >= 1);

        Fix2 p(false);
        p.n.teletransportarJugador({1680, 368});
        p.avanzar(0.3);
        p.n.teletransportarJugador({1700, 40});
        EntradaJugador w; w.arriba = true;
        p.avanzar(0.6, w);
        CHECK(p.oido.n(Sonido::PARAGUAS) == 1 && p.oido.n(Sonido::RECOGER) >= 1);

        Fix2 a;
        a.n.teletransportarJugador({1500, 440});
        a.avanzar(1.5);
        a.oido.limpiar();
        a.n.teletransportarJugador({1920, 690});
        a.avanzar(0.3);
        CHECK(a.oido.n(Sonido::SPLASH) == 1 && a.oido.n(Sonido::GOLPE_JUGADOR) == 0);

        Fix2 c(true);
        c.n.teletransportarJugador({760, 600});
        c.j().agregarItem(TipoItem::PASABOCAS);
        EntradaJugador q; q.habilidad = true;
        c.paso(q);
        c.avanzar(1.5, eje(1));
        CHECK(c.oido.n(Sonido::BARRICADA) == 1 && c.oido.n(Sonido::CARTMAN_COME) == 1);
    });
    seccion("Nivel 2: al tercer impacto se oye la espada caer", [] {
        Fix2 f;
        f.n.teletransportarJugador({4300, 600});
        f.avanzar(1.5);
        for (int i = 0; i < 3; ++i) { f.n.teletransportarJugador({4560, 650}); f.avanzar(0.05); f.avanzar(2.6); }
        CHECK(f.oido.n(Sonido::ESPADA_CAE) == 1);
    });
    seccion("Nivel 2: la marcha del frente sube al acercarse; si alcanza al jugador, suena la captura", [] {
        Fix2 f(true, false, true);
        f.avanzar(0.1);
        const double lejos = f.audio().bucle(Bucle::MARCHA);
        f.n.setFrente(f.j().getPosicion().x - 260.0);
        const double cerca = f.audio().bucle(Bucle::MARCHA);
        CHECK(lejos > 0.0 && cerca > lejos && cerca <= 1.0);
        f.avanzar(20.0);
        CHECK(f.n.terminado() && f.oido.n(Sonido::CAPTURA) == 1);
        CHECK(f.audio().bucle(Bucle::MARCHA) == 0.0);
        Fix2 sin(true, false, false);
        CHECK(sin.audio().bucle(Bucle::MARCHA) == 0.0);                    // sin frente, sin marcha
    });
    seccion("Nivel 2: Comandante: orden al empezar, música de pelea, pisotones y derrota", [] {
        Fix2 f;
        CHECK(f.audio().musica == Musica::NIVEL2);
        f.n.teletransportarJugador({5300, 600});
        f.avanzar(0.3);
        CHECK(f.n.peleaIniciada() && f.audio().musica == Musica::COMANDANTE);
        CHECK(f.oido.n(Sonido::COMANDANTE_ORDENA) == 1);
        const Comandante* c = f.n.getComandante();
        if (!c) { CHECK(false); return; }
        for (int k = 0; k < 3 && c->estaVivo(); ++k) {
            f.n.teletransportarJugador({c->getPosicion().x, 200});
            f.avanzar(1.0);
            f.avanzar(Const::COMANDANTE_INVULNERABLE_S);
        }
        CHECK(!c->estaVivo());
        CHECK(f.oido.n(Sonido::PISOTON) >= 3 && f.oido.n(Sonido::COMANDANTE_VENCIDO) == 1);
        CHECK(f.audio().musica == Musica::NIVEL2);                         // vencido: vuelve la música de la calle
    });
    seccion("Nivel 2: refuerzos con orden del Comandante; granadas con mecha y explosión", [] {
        Fix2 f(true, true);
        f.n.teletransportarJugador({5300, 600});
        double mecha = 0;
        for (int i = 0; i < 120 * 15 && f.oido.n(Sonido::EXPLOSION) == 0; ++i) { f.paso(); mecha = std::max(mecha, f.audio().bucle(Bucle::MECHA)); }
        CHECK(f.oido.n(Sonido::EXPLOSION) >= 1 && mecha > 0.5);
        const Comandante* c = f.n.getComandante();
        if (!c) { CHECK(false); return; }
        f.oido.limpiar();
        f.n.setEnemigosActivos(false);
        f.n.teletransportarJugador({c->getPosicion().x, 200});
        f.avanzar(1.0);
        f.n.setEnemigosActivos(true);
        f.avanzar(0.05);
        CHECK(f.oido.n(Sonido::COMANDANTE_ORDENA) == 1);                   // «¡refuerzos!»
    });
    seccion("Nivel 2: victoria: arranca el carro y callan los bucles", [] {
        Fix2 f(true, false, true);
        f.avanzar(0.2);
        f.n.forzarFinParaPruebas(EstadoNivel2::VICTORIA);
        f.oido.oir(f.n.tomarSonidos());
        CHECK(f.oido.n(Sonido::CARRO_ARRANCA) == 1);
        double suma = 0; for (double b : f.audio().bucles) suma += b;
        CHECK(suma == 0.0);
    });
}

// ---------------------------------------------------------------------------------------------- Aplicación
static void pulsar(Aplicacion& a, Tecla t) { a.teclaPresionada(t); a.teclaSoltada(t); }
static void correr(Aplicacion& a, double s, Oido* o = nullptr) {
    for (double t = 0; t < s; t += 1.0 / 60) { a.actualizar(1.0 / 60); if (o) o->oir(a.tomarSonidos()); }
}

static bool hayTexto(const Aplicacion& app, const std::string& t) {
    Escena e; app.dibujar(e);
    for (const Cmd& c : e.cmds) if (c.tipo == TipoCmd::TEXTO && c.texto.find(t) != std::string::npos) return true;
    return false;
}

static void pruebasAplicacion() {
    seccion("Menús: música del menú; mover el foco y aceptar suenan", [] {
        Aplicacion app(g_assets, "");
        CHECK(app.iniciar());
        Oido o;
        CHECK(app.estadoAudio().musica == Musica::MENU);
        pulsar(app, Tecla::ABAJO);
        pulsar(app, Tecla::ARRIBA);
        o.oir(app.tomarSonidos());
        CHECK(o.n(Sonido::MENU_MOVER) == 1);                               // dos movimientos en el mismo cuadro: uno solo
        pulsar(app, Tecla::ACEPTAR);                                       // Jugar
        o.oir(app.tomarSonidos());
        CHECK(o.n(Sonido::MENU_ACEPTAR) == 1 && app.estado() == EstadoJuego::SELECCION);
        CHECK(app.estadoAudio().musica == Musica::MENU);
        pulsar(app, Tecla::DERECHA);                                       // Butters
        pulsar(app, Tecla::DERECHA);                                       // ya está en Butters: no suena otra vez
        o.limpiar(); o.oir(app.tomarSonidos());
        CHECK(o.n(Sonido::MENU_MOVER) == 1);
        app.mouseMovido(10, 10);                                           // el mouse lejos de los botones: nada
        o.limpiar(); o.oir(app.tomarSonidos());
        CHECK(o.veces.empty());
    });
    seccion("Partida: música del nivel; la pausa baja la música, calla los bucles y suena", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.tomarSonidos();
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.estadoAudio().musica == Musica::NIVEL1);
        app.nivel()->forzarAlarma({400, 1360});
        CHECK(app.estadoAudio().musica == Musica::ALARMA && app.estadoAudio().bucle(Bucle::ALARMA) > 0.0);
        Oido o;
        pulsar(app, Tecla::PAUSA);
        o.oir(app.tomarSonidos());
        const EstadoAudio p = app.estadoAudio();
        CHECK(o.n(Sonido::PAUSA) == 1 && app.estado() == EstadoJuego::PAUSA);
        CHECK(p.musica == Musica::ALARMA && p.volumenMusica < 0.5 && p.bucle(Bucle::ALARMA) == 0.0);
        pulsar(app, Tecla::PAUSA);
        o.oir(app.tomarSonidos());
        CHECK(o.n(Sonido::PAUSA) == 2 && app.estadoAudio().volumenMusica == 1.0);
        // los pasos del nivel llegan por la Aplicación
        app.teclaPresionada(Tecla::DERECHA); correr(app, 1.0, &o); app.teclaSoltada(Tecla::DERECHA);
        CHECK(o.n(Sonido::PASOS) >= 2);
    });
    seccion("Fin de nivel: música de victoria o de derrota (desde que termina, antes de la pantalla)", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::DERROTA_CAPTURAS);
        correr(app, 0.1);
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.estadoAudio().musica == Musica::DERROTA);
        correr(app, 2.0);
        CHECK(app.estado() == EstadoJuego::DERROTA && app.estadoAudio().musica == Musica::DERROTA);
        pulsar(app, Tecla::ACEPTAR);                                       // Reintentar
        CHECK(app.estadoAudio().musica == Musica::NIVEL1);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA);
        correr(app, 2.0);
        CHECK(app.estado() == EstadoJuego::VICTORIA && app.estadoAudio().musica == Musica::VICTORIA);
        pulsar(app, Tecla::ACEPTAR);                                       // Ir al Nivel 2
        CHECK(app.numeroNivel() == 2 && app.estadoAudio().musica == Musica::NIVEL2);
        CHECK(app.estadoAudio().bucle(Bucle::MARCHA) > 0.0);
    });
    seccion("Tecla M: silencio total (efectos, música y bucles) y cartel en pantalla", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        pulsar(app, Tecla::SILENCIO);
        CHECK(app.silenciado() && app.estadoAudio().silencio);
        CHECK(hayTexto(app, "Sonido apagado"));
        pulsar(app, Tecla::ABAJO);
        CHECK(app.tomarSonidos().empty());
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        Oido o;
        app.teclaPresionada(Tecla::DERECHA); correr(app, 1.0, &o); app.teclaSoltada(Tecla::DERECHA);
        CHECK(o.veces.empty());                                            // el nivel sigue, pero en silencio
        pulsar(app, Tecla::SILENCIO);
        CHECK(!app.silenciado() && hayTexto(app, "Sonido activado"));
        correr(app, 2.5);
        CHECK(!hayTexto(app, "Sonido activado"));                          // el cartel se va solo
    });
    seccion("Sin Qt Multimedia: el menú lo avisa", [] {
        Aplicacion app(g_assets, "");
        app.iniciar();
        CHECK(!hayTexto(app, "Qt Multimedia"));
        app.setAudioDisponible(false);
        CHECK(hayTexto(app, "Qt Multimedia"));
    });
    seccion("Easter egg: el desbloqueo tiene su sonido", [] {
        const ModoEasterEgg antes = ProgresoSecreto::modo();
        ProgresoSecreto::setModo(ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO);
        Aplicacion app(g_assets, "");
        app.iniciar();
        Oido o;
        pulsar(app, Tecla::ACEPTAR); pulsar(app, Tecla::ACEPTAR);
        app.nivel()->forzarFinParaPruebas(EstadoNivel1::VICTORIA);
        correr(app, 2.0, &o);
        CHECK(o.n(Sonido::DESBLOQUEO) == 0);                               // con un solo nivel todavía no
        pulsar(app, Tecla::ACEPTAR);
        app.nivel2()->forzarFinParaPruebas(EstadoNivel2::VICTORIA);
        correr(app, 2.0, &o);
        CHECK(app.avisoDesbloqueoVisible() && o.n(Sonido::DESBLOQUEO) == 1 && o.n(Sonido::CARRO_ARRANCA) == 1);
        ProgresoSecreto::setModo(antes);
    });
}

int main(int argc, char** argv) {
    if (argc > 1) g_assets = argv[1];
    std::cout << "Pruebas del sonido (assets: " << g_assets << ")\n";
    pruebasArchivos();
    pruebasJugador();
    pruebasNivel1();
    pruebasNivel2();
    pruebasAplicacion();
    std::cout << (g_fallos == 0 ? "TODO OK" : "HAY FALLOS") << " — " << (g_checks - g_fallos) << "/" << g_checks << " comprobaciones\n";
    return g_fallos == 0 ? 0 : 1;
}
